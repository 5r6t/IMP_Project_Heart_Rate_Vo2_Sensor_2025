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
#include "max30102.h"
#include "spo2_algorithm.h"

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
static int finger_on_count = 0;
static int finger_off_count = 0;

static float dc_estimate = 0;
static int32_t prev2_ac = 0;
static int32_t prev_ac = 0;
static int64_t last_beat_ms = 0;
static int64_t refractory_until_ms = 0;
static int bpm = 0;

static int bpm_hist[BPM_AVG_SIZE];
static int bpm_index = 0;

static encoder_t enc;
static max30102_t max_dev;

// spo2
static int32_t spo2_val = -999;
static int8_t spo2_ok = 0;

///////////////////////////////////////////////////////////////////////////////
static void ui_draw_temp(SSD1306_t *dev)
{
    if (isnan(last_temp_c))
        oled_line16(dev, LINE_TEMP, "Temp: --.-C");
    else
        oled_line16(dev, LINE_TEMP, "Temp:%5.1fC", (double)last_temp_c);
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
        max30102_config_hr(&max_dev);
    }
    else
    {
        max30102_config_spo2(&max_dev);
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

// DEBUG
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
    ESP_ERROR_CHECK(max30102_init(&max_dev, I2C_PORT, MAX30102_DEFAULT_ADDR));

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
            if (max30102_read_temperature(&max_dev, &t))
                last_temp_c = t;
            else
                last_temp_c = NAN;
        }

        ui_draw_temp(&dev);

        // UI
        ui_update(&dev);
        ui_draw_menu(&dev);

        int32_t ir = 0, red = 0;
        if (!max30102_read_sample(&max_dev, &red, &ir))
            continue;

        int64_t ts_ms = esp_timer_get_time() / 1000;

        // Always show live readings
        //draw_status(&dev, current_mode, ir, red);

        // Finger detect
        if (!finger_present)
        {
            if (ir > IR_PROXIMITY_CLOSE)
            {
                if (++finger_on_count >= FINGER_STABLE_SAMPLES)
                {
                    finger_present = true;
                    finger_on_count = 0;
                    finger_off_count = 0;
                    finger_time_ms = ts_ms;
                    dsp_reset(ir);
                    spo2_algo_reset();
                    oled_line16(&dev, LINE_USR_NOTIF, "Keep still...");
                    vTaskDelay(pdMS_TO_TICKS(500)); // 1/2s
                    max30102_fifo_clear(&max_dev);
                }
            }
            else
            {
                finger_on_count = 0;
            }
        }
        else
        {
            if (ir < IR_PROXIMITY_FAR)
            {
                if (++finger_off_count >= FINGER_STABLE_SAMPLES)
                {
                    finger_present = false;
                    finger_on_count = 0;
                    finger_off_count = 0;
                    dsp_reset(0);
                    spo2_algo_reset();
                    oled_line16(&dev, LINE_USR_NOTIF, "Touch the sensor.");
                }
            }
            else
            {
                finger_off_count = 0;
            }
        }

        if (!finger_present)
            continue;

        if (current_mode == MODE_HR)
        {
            if (process_ir_sample(ir, ts_ms))
            {
                int avg = bpm_average(bpm);
                oled_line16(&dev, LINE_BPM_SPO2, "HR:  %d BPM", avg);
                oled_line16(&dev, LINE_USR_NOTIF, "Hold to settle.");
            }
        }
        else // MODE_SPO2
        {
            if (spo2_algo_update_100sps((uint32_t)ir, (uint32_t)red, &spo2_val, &spo2_ok))
            {
                if (spo2_ok) 
                {
                    oled_line16(&dev, LINE_BPM_SPO2, "SpO2:%d%%", (int)spo2_val);
                    oled_line16(&dev, LINE_USR_NOTIF, "Hold to settle.");
                }
                else
                    oled_line16(&dev, 4, "SpO2: --");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS)); // 10ms
    }
}
