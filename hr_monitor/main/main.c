#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "driver/i2c.h"
#include "driver/gpio.h"

#include "main.h"
#include "ssd1306.h"
#include "encoder.h"

/* ========== Pins / HW ========= */

#define I2C_PORT I2C_NUM_0
#define SDA_GPIO 21
#define SCL_GPIO 22

#define ENC_CLK_GPIO 25
#define ENC_DT_GPIO 26
#define ENC_SW_GPIO 27

#define MAX30102_ADDR 0x57

/* ========= MAX30102 regs ========= */

#define REG_INTR_STATUS_1 0x00
#define REG_INTR_STATUS_2 0x01
#define REG_FIFO_WR_PTR 0x04
#define REG_OVF_COUNTER 0x05
#define REG_FIFO_RD_PTR 0x06
#define REG_FIFO_DATA 0x07
#define REG_FIFO_CONFIG 0x08
#define REG_MODE_CONFIG 0x09
#define REG_SPO2_CONFIG 0x0A
#define REG_LED1_PA 0x0C
#define REG_LED2_PA 0x0D

/* ========= Sampling ========= */

#define SAMPLE_PERIOD_MS 10 // 100 Hz

/* ========= BPM / DSP (simple peak detect) ========= */

#define DC_ALPHA 0.90f
#define PEAK_THRESHOLD 250

#define MIN_BPM 40
#define MAX_BPM 180
#define REFRACTORY_MS 400
#define SIGNAL_SETTLE_MS 1000
#define BPM_AVG_SIZE 4

/* ========= Proximity detection ========= */

#define IR_PROXIMITY_CLOSE 70000
#define IR_PROXIMITY_FAR 30000

/* ========= UI / Modes ========= */

enum {
    LINE_HEADER = 0,
    LINE_1 = 1,
    LINE_2 = 2,
    LINE_TEMP = 4,
    LINE_BPM_SPO2 = 5,
    LINE_USR_NOTIF = 7
};

typedef enum
{
    MODE_HR = 0,   // HR view (IR only, implemented via SpO2 mode with RED disabled)
    MODE_SPO2 = 1, // SpO2 view (RED+IR)
} ui_mode_t;

/* ========= SPO2 related ========= */

#define SPO2_BUF_LEN 100
#define SPO2_UPDATE_STEP 25
#define SPO2_SR_HZ 100
#define SMP_AVE 4
#define EFFECTIVE_SPS (SPO2_SR_HZ / SMP_AVE) // 25
#define SAMPLE_DT_MS (1000 / EFFECTIVE_SPS)  // 40

static void oled_line16(SSD1306_t *dev, int line, const char *fmt, ...)
{
    char buf[17];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    // pad with spaces to fully overwrite old text
    int n = (int)strlen(buf);
    if (n > 16)
        n = 16;
    for (int i = n; i < 16; i++)
        buf[i] = ' ';
    buf[16] = '\0';

    ssd1306_display_text(dev, line, buf, 16, false);
}

static float last_temp_c = NAN;
static int64_t next_temp_ms = 0;

static ui_mode_t current_mode = MODE_HR;
static ui_mode_t selected_mode = MODE_HR;

/* UI lock to prevent accidental extra encoder steps after a mode switch */
static int64_t ui_lock_until_ms = 0;

static bool finger_present = false;
static int64_t finger_time_ms = 0;

static float dc_estimate = 0;
static int32_t prev2_ac = 0;
static int32_t prev_ac = 0;
static int64_t last_beat_ms = 0;
static int64_t refractory_until_ms = 0;
static int bpm = 0;

static int bpm_hist[BPM_AVG_SIZE];
static int bpm_index = 0;

static encoder_t enc;

// spo2
static uint32_t ir_buf[SPO2_BUF_LEN];
static uint32_t red_buf[SPO2_BUF_LEN];
static int buf_fill = 0;
static int step_fill = 0;

static int32_t spo2_val = -999, algo_hr = 0;
static int8_t spo2_ok = 0, hr_ok = 0;

///////////////////////////////////////////////////////////////////////////////
static void ui_draw_temp(SSD1306_t *dev)
{
    if (isnan(last_temp_c))
        oled_line16(dev, LINE_TEMP, "Temp: --.-C");
    else
        oled_line16(dev, LINE_TEMP, "Temp:%5.1fC", (double)last_temp_c);
}

static void spo2_buf_reset(void)
{
    buf_fill = 0;
    step_fill = 0;
}

static void spo2_buf_push(uint32_t ir, uint32_t red)
{
    if (buf_fill < SPO2_BUF_LEN)
    {
        ir_buf[buf_fill] = ir;
        red_buf[buf_fill] = red;
        buf_fill++;
        if (buf_fill == SPO2_BUF_LEN)
            step_fill = 0;
        return;
    }

    // Collect 25 new samples into tail, then shift and repeat
    ir_buf[SPO2_BUF_LEN - SPO2_UPDATE_STEP + step_fill] = ir;
    red_buf[SPO2_BUF_LEN - SPO2_UPDATE_STEP + step_fill] = red;
    step_fill++;

    if (step_fill >= SPO2_UPDATE_STEP)
    {
        memmove(ir_buf, ir_buf + SPO2_UPDATE_STEP, (SPO2_BUF_LEN - SPO2_UPDATE_STEP) * sizeof(uint32_t));
        memmove(red_buf, red_buf + SPO2_UPDATE_STEP, (SPO2_BUF_LEN - SPO2_UPDATE_STEP) * sizeof(uint32_t));
        step_fill = 0;
    }
}

static void spo2_reset_buf(void)
{
    buf_fill = 0;
    step_fill = 0;
    spo2_val = -999;
    spo2_ok = 0;
}

static void bpm_reset(void)
{
    memset(bpm_hist, 0, sizeof(bpm_hist));
    bpm_index = 0;
    bpm = 0;
}

static int bpm_average(int new_bpm)
{
    bpm_hist[bpm_index++] = new_bpm;
    bpm_index %= BPM_AVG_SIZE;

    int sum = 0, count = 0;
    for (int i = 0; i < BPM_AVG_SIZE; i++)
    {
        if (bpm_hist[i] > 0)
        {
            sum += bpm_hist[i];
            count++;
        }
    }
    return count ? (sum / count) : 0;
}

static void dsp_reset(int32_t ir)
{
    dc_estimate = (float)ir;
    prev2_ac = 0;
    prev_ac = 0;
    last_beat_ms = 0;
    refractory_until_ms = 0;
    bpm_reset();
}

static bool process_ir_sample(int32_t ir, int64_t now_ms)
{
    if (now_ms - finger_time_ms < SIGNAL_SETTLE_MS)
        return false;

    dc_estimate = DC_ALPHA * dc_estimate + (1.0f - DC_ALPHA) * (float)ir;
    int32_t ac = ir - (int32_t)dc_estimate;

    bool beat = false;

    if (now_ms > refractory_until_ms)
    {
        // local max: prev2 < prev > current
        if ( (prev2_ac < prev_ac) && (prev_ac > ac) && (prev_ac > PEAK_THRESHOLD) )
        {
            if (last_beat_ms != 0)
            {
                int64_t dt = now_ms - last_beat_ms;
                if (dt > 0)
                {
                    int candidate = (int)(60000 / dt);
                    if (candidate >= MIN_BPM && candidate <= MAX_BPM)
                    {
                        bpm = candidate;
                        beat = true;
                    }
                }
            }
            last_beat_ms = now_ms;
            refractory_until_ms = now_ms + REFRACTORY_MS;
        }
    }

    prev2_ac = prev_ac;
    prev_ac = ac;
    return beat;
}

/* =================== MAX30102 ===================*/

static esp_err_t max30102_read_reg(uint8_t reg, uint8_t *value)
{
    return i2c_master_write_read_device(
        I2C_PORT, MAX30102_ADDR,
        &reg, 1,
        value, 1,
        pdMS_TO_TICKS(100));
}

static bool max30102_read_sample(int32_t *red, int32_t *ir)
{
    uint8_t reg = REG_FIFO_DATA;
    uint8_t d[6];

    if (i2c_master_write_read_device(
            I2C_PORT, MAX30102_ADDR,
            &reg, 1, d, sizeof(d),
            pdMS_TO_TICKS(100)) != ESP_OK)
        return false;

    int32_t led1 = ((((int32_t)d[0] << 16) | ((int32_t)d[1] << 8) | d[2]) & 0x03FFFF);
    int32_t led2 = ((((int32_t)d[3] << 16) | ((int32_t)d[4] << 8) | d[5]) & 0x03FFFF);

    *ir = led1;
    *red = led2;
    return true;
}

// Reads ONE SpO2-mode sample (6 bytes): LED1 triplet then LED2 triplet.
static bool max30102_read_one_sample(int32_t *red, int32_t *ir)
{
    uint8_t reg = REG_FIFO_DATA;
    uint8_t d[6];

    if (i2c_master_write_read_device(I2C_PORT, MAX30102_ADDR, &reg, 1, d, sizeof(d), pdMS_TO_TICKS(100)) != ESP_OK)
        return false;

    int32_t led1 = ((((int32_t)d[0] << 16) | ((int32_t)d[1] << 8) | d[2]) & 0x03FFFF);
    int32_t led2 = ((((int32_t)d[3] << 16) | ((int32_t)d[4] << 8) | d[5]) & 0x03FFFF);

    *ir = led1; // your confirmed mapping
    *red = led2;
    return true;
}

static esp_err_t max30102_write_reg(uint8_t reg, uint8_t value)
{
    uint8_t data[2] = {reg, value};
    return i2c_master_write_to_device(
        I2C_PORT, MAX30102_ADDR,
        data, sizeof(data),
        pdMS_TO_TICKS(100));
}


static void max30102_fifo_clear(void)
{
    (void)max30102_write_reg(REG_FIFO_WR_PTR, 0x00);
    (void)max30102_write_reg(REG_OVF_COUNTER, 0x00);
    (void)max30102_write_reg(REG_FIFO_RD_PTR, 0x00);

    uint8_t tmp;
    (void)max30102_read_reg(REG_INTR_STATUS_1, &tmp);
    (void)max30102_read_reg(REG_INTR_STATUS_2, &tmp);
}

/* FIFO in SpO2 mode gives LED1 sample then LED2 sample. So: led1 -> IR, led2 -> RED. */
static bool max30102_read_red_ir(int32_t *red, int32_t *ir)
{
    uint8_t reg = REG_FIFO_DATA;
    uint8_t d[6];

    esp_err_t err = i2c_master_write_read_device(
        I2C_PORT, MAX30102_ADDR,
        &reg, 1,
        d, sizeof(d),
        pdMS_TO_TICKS(100));

    if (err != ESP_OK)
        return false;

    int32_t led1 = (((int32_t)d[0] << 16) | ((int32_t)d[1] << 8) | d[2]) & 0x03FFFF;
    int32_t led2 = (((int32_t)d[3] << 16) | ((int32_t)d[4] << 8) | d[5]) & 0x03FFFF;

    *ir = led1;  // swapped mapping: LED1 = IR
    *red = led2; // swapped mapping: LED2 = RED
    return true;
}

static void max30102_config_hr(void)
{
    (void)max30102_write_reg(REG_MODE_CONFIG, 0x40);
    vTaskDelay(pdMS_TO_TICKS(50));

    (void)max30102_write_reg(REG_MODE_CONFIG, 0x03);                      // SpO2 mode (6-byte FIFO)
    (void)max30102_write_reg(REG_FIFO_CONFIG, 0x40);                      // SMP_AVE=4 (bits 7:5)
    (void)max30102_write_reg(REG_SPO2_CONFIG, 0x27); // 0x27: 100sps, PW=411us

    (void)max30102_write_reg(REG_LED1_PA, 0x1F); // IR on
    (void)max30102_write_reg(REG_LED2_PA, 0x00); // RED off

    max30102_fifo_clear();
}

static void max30102_config_spo2(void)
{
    (void)max30102_write_reg(REG_MODE_CONFIG, 0x40);
    vTaskDelay(pdMS_TO_TICKS(50));

    (void)max30102_write_reg(REG_MODE_CONFIG, 0x03);
    (void)max30102_write_reg(REG_FIFO_CONFIG, 0x40);
    (void)max30102_write_reg(REG_SPO2_CONFIG, 0x27); // 0x27

    (void)max30102_write_reg(REG_LED1_PA, 0x1F); // IR
    (void)max30102_write_reg(REG_LED2_PA, 0x1F); // RED

    max30102_fifo_clear();
}

/* =================== Initialize =================== */

static void encoder_setup(void)
{
    encoder_config_t cfg = {
        .pin_clk = (gpio_num_t)ENC_CLK_GPIO,
        .pin_dt = (gpio_num_t)ENC_DT_GPIO,
        .pin_sw = (gpio_num_t)ENC_SW_GPIO,

        .pullup_enable = true,
        .step_on_falling_edge = true,
        .invert_direction = false,

        .button_active_low = true,
        .button_debounce_ms = 300,
    };

    ESP_ERROR_CHECK(encoder_init(&enc, &cfg));
}

static void i2c_init_bus(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = SDA_GPIO,
        .scl_io_num = SCL_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 400000,
    };
    i2c_param_config(I2C_PORT, &conf);
    i2c_driver_install(I2C_PORT, conf.mode, 0, 0, 0);
}

/* =================== UI =================== */

static void ui_draw_menu(SSD1306_t *dev)
{
    char l1[16], l2[16];

    snprintf(l1, sizeof(l1), "\t%c HR", (current_mode == MODE_HR) ? '>' : ' ');
    snprintf(l2, sizeof(l2), "\t%c SpO2", (current_mode == MODE_SPO2) ? '>' : ' ');

    oled_line16(dev, LINE_1, "%s", l1);
    oled_line16(dev, LINE_2, "%s", l2);
}

static void switch_mode(ui_mode_t new_mode, SSD1306_t *dev)
{
    current_mode = new_mode;
    selected_mode = current_mode; // keep selection in sync after switching

    // Lock UI -- prevent extra steps right after switching
    ui_lock_until_ms = esp_timer_get_time() / 1000 + 250;

    finger_present = false;
    dsp_reset(0);

    if (current_mode == MODE_HR)
    {
        max30102_config_hr();
    }
    else
    {
        max30102_config_spo2();
    }
}

static void ui_update(SSD1306_t *dev)
{
    int64_t now_ms = esp_timer_get_time() / 1000;
    if (now_ms < ui_lock_until_ms)
        return;

    int delta = encoder_get_delta(&enc);

    if (delta != 0)
    {
        selected_mode = (selected_mode == MODE_HR) ? MODE_SPO2 : MODE_HR;
    }

    if (encoder_button_pressed(&enc))
    {
        switch_mode(selected_mode, dev);
    }
}

/* =================== Temperature =================== */

static bool max30102_read_temperature(float *temp_c)
{
    (void)max30102_write_reg(0x21, 0x01); // start conversion
    vTaskDelay(pdMS_TO_TICKS(30));

    uint8_t tint_raw, tfrac_raw;
    if (max30102_read_reg(0x1F, &tint_raw) != ESP_OK)
        return false;
    if (max30102_read_reg(0x20, &tfrac_raw) != ESP_OK)
        return false;

    int8_t tint = (int8_t)tint_raw;
    *temp_c = tint + (tfrac_raw & 0x0F) * 0.0625f;
    return true;
}

static bool spo2_window_full = false;
static int spo2_decim = 0; // 0..3, keep every 4th sample -> 25sps from 100sps


static void spo2_buf_push_25sps(uint32_t ir, uint32_t red)
{
    // Build initial window
    if (!spo2_window_full)
    {
        ir_buf[buf_fill] = ir;
        red_buf[buf_fill] = red;
        buf_fill++;

        if (buf_fill >= SPO2_BUF_LEN)
        {
            spo2_window_full = true;
            step_fill = 0;
        }
        return;
    }

    // Sliding window: shift first, then write new 25-sample chunk into tail
    if (step_fill == 0)
    {
        memmove(ir_buf, ir_buf + SPO2_UPDATE_STEP, (SPO2_BUF_LEN - SPO2_UPDATE_STEP) * sizeof(uint32_t));
        memmove(red_buf, red_buf + SPO2_UPDATE_STEP, (SPO2_BUF_LEN - SPO2_UPDATE_STEP) * sizeof(uint32_t));
    }

    int tail = (SPO2_BUF_LEN - SPO2_UPDATE_STEP) + step_fill;
    ir_buf[tail] = ir;
    red_buf[tail] = red;

    step_fill++;
    if (step_fill >= SPO2_UPDATE_STEP)
        step_fill = 0; // marks “window updated”
}

static void spo2_compute_simple(void)
{
    if (!spo2_window_full)
    {
        spo2_ok = 0;
        return;
    }

    // DC means
    double ir_mean = 0, red_mean = 0;
    for (int i = 0; i < SPO2_BUF_LEN; i++)
    {
        ir_mean += ir_buf[i];
        red_mean += red_buf[i];
    }
    ir_mean /= SPO2_BUF_LEN;
    red_mean /= SPO2_BUF_LEN;

    // Reject if finger is weak / LEDs off / nonsense
    if (ir_mean < 5000 || red_mean < 1000)
    {
        spo2_ok = 0;
        return;
    }

    // AC RMS
    double ir_ac2 = 0, red_ac2 = 0;
    for (int i = 0; i < SPO2_BUF_LEN; i++)
    {
        double ir_ac = (double)ir_buf[i] - ir_mean;
        double red_ac = (double)red_buf[i] - red_mean;
        ir_ac2 += ir_ac * ir_ac;
        red_ac2 += red_ac * red_ac;
    }
    double ir_rms = sqrt(ir_ac2 / SPO2_BUF_LEN);
    double red_rms = sqrt(red_ac2 / SPO2_BUF_LEN);

    // Need some pulsation; otherwise SpO2 is garbage
    if (ir_rms < 30 || red_rms < 30)
    {
        spo2_ok = 0;
        return;
    }

    // Ratio of ratios
    double R = (red_rms / red_mean) / (ir_rms / ir_mean);

    // Common practical approximation (not medical grade, but works for demo)
    double spo2 = 110.0 - 25.0 * R;

    if (spo2 < 0)
        spo2 = 0;
    if (spo2 > 100)
        spo2 = 100;

    // Validity gate (tune if needed)
    if (R < 0.2 || R > 2.0)
    {
        spo2_ok = 0;
        return;
    }

    spo2_val = (int32_t)lround(spo2);
    spo2_ok = 1;
}

static void draw_status(SSD1306_t *dev, ui_mode_t mode, int32_t ir, int32_t red)
{
    if (mode == MODE_SPO2)
        oled_line16(dev, LINE_HEADER, "IR:%3ldk RED:%ldk", (long)(ir / 1000), (long)(red / 1000));
    else
        oled_line16(dev, LINE_HEADER, "IR:%3ldk RED: --", (long)(ir / 1000));
}
/* ========= Main ========= */
void app_main(void)
{
    SSD1306_t dev;

    i2c_init_bus();
    encoder_setup();

    spi_master_init(&dev,
                    CONFIG_MOSI_GPIO,
                    CONFIG_SCLK_GPIO,
                    CONFIG_CS_GPIO,
                    CONFIG_DC_GPIO,
                    CONFIG_RESET_GPIO);

    ssd1306_init(&dev, 128, 64);
    ssd1306_clear_screen(&dev, false);

    // Start in HR mode
    switch_mode(MODE_HR, &dev);
    oled_line16(&dev, LINE_HEADER, "Mode:");
    oled_line16(&dev, LINE_USR_NOTIF, "Touch the sensor.");
    while (1)
    {
        int64_t now_ms = esp_timer_get_time() / 1000;

        if (now_ms >= next_temp_ms)
        {
            next_temp_ms = now_ms + 1000;

            float t;
            if (max30102_read_temperature(&t))
                last_temp_c = t;
            else
                last_temp_c = NAN;
        }

        ui_draw_temp(&dev);

        // UI
        ui_update(&dev);
        ui_draw_menu(&dev);

        int32_t ir = 0, red = 0;
        if (!max30102_read_sample(&red, &ir))
            continue;

        int64_t ts_ms = esp_timer_get_time() / 1000;

        // Always show live readings
        //draw_status(&dev, current_mode, ir, red);

        // Finger detect
        if (!finger_present && ir > IR_PROXIMITY_CLOSE)
        {
            finger_present = true;
            finger_time_ms = ts_ms;
            dsp_reset(ir);
            spo2_reset_buf();
            oled_line16(&dev, LINE_USR_NOTIF, "Keep still...");
            vTaskDelay(pdMS_TO_TICKS(500)); // 1/2s
        }

        if (!finger_present)
            continue;
            
        else if (finger_present && ir < IR_PROXIMITY_FAR)
        {
            finger_present = false;
            dsp_reset(0);
            spo2_reset_buf();
            oled_line16(&dev, LINE_USR_NOTIF, "Touch the sensor.");
            
        }

        if (current_mode == MODE_HR)
        {
            if (process_ir_sample(ir, ts_ms))
            {
                int avg = bpm_average(bpm);
                oled_line16(&dev, LINE_BPM_SPO2, "BPM:  %d/min", avg);
                vTaskDelay(pdMS_TO_TICKS(500)); // 1/2s
                oled_line16(&dev, LINE_USR_NOTIF, "Wait for more acc res.");
            }
        }
        else // MODE_SPO2
        {
            // keep FIFO drained at 100Hz, but only feed algorithm at 25Hz
            spo2_decim = (spo2_decim + 1) & 3;
            if (spo2_decim == 0)
            {
                spo2_buf_push_25sps((uint32_t)ir, (uint32_t)red);

                // Recompute once per “window update” (every 25 pushed samples)
                if (spo2_window_full && step_fill == 0)
                {
                    spo2_compute_simple();

                    if (spo2_ok) 
                    {
                        oled_line16(&dev, LINE_BPM_SPO2, "SpO2:%d%%", (int)spo2_val);
                        oled_line16(&dev, LINE_USR_NOTIF, "Let go now.");
                    }
                    else
                        oled_line16(&dev, 4, "SpO2: --");
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS)); // 10ms
    }
}
