#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "ssd1306.h"
#include "driver/i2c.h"

#define I2C_PORT I2C_NUM_0
#define SDA_GPIO 21
#define SCL_GPIO 22

#define MAX30102_ADDR 0x57
#define REG_PART_ID 0xFF

#define IR_NO_FINGER_MAX 3000
#define IR_FINGER_MIN 10000

static void max30102_write_reg(uint8_t reg, uint8_t value);
static int32_t read_ir_value(void);
int32_t MAX30102_baseline(void);
static void MAX30102_config(void);


void i2c_init(void)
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

static esp_err_t max30102_read(uint8_t reg, uint8_t *data)
{
    return i2c_master_write_read_device(
        I2C_PORT,
        MAX30102_ADDR,
        &reg, 1,
        data, 1,
        pdMS_TO_TICKS(100));
}



// helpers so I don't go crazy
void wait_approx_1s(void)
{
    vTaskDelay(pdMS_TO_TICKS(1000));
}

void print_start_msg(SSD1306_t *d)
{
    ssd1306_display_text(d, 0, "Ahoj Lia", 8, false);
    ssd1306_display_text(d, 2, "^w^", 3, false);
    ssd1306_display_text(d, 6, "Milujem ta:)", 12, false);
    wait_approx_1s();
    ssd1306_clear_line(d, 2, false);
    ssd1306_clear_line(d, 6, false);
    ssd1306_display_text(d, 6, "Welcome ^w^", 11, false);
    wait_approx_1s();

}

bool detect_hr(void)
{
    return false;
}

void measure_hr(void) 
{
    return;
}

static void MAX30102_config(void)
{
    max30102_write_reg(0x09, 0x40); // reset
    vTaskDelay(pdMS_TO_TICKS(50));

    max30102_write_reg(0x09, 0x02); // HR-only mode (IR only)

    max30102_write_reg(0x08, 0x00); // FIFO avg = 1, no rollover

    max30102_write_reg(0x0A, 0x03); // ADC=2048, 100Hz, 69us

    max30102_write_reg(0x0C, 0x0F); // IR LED ~6mA

    max30102_write_reg(0x04, 0x00);
    max30102_write_reg(0x05, 0x00);
    max30102_write_reg(0x06, 0x00);
}

int32_t MAX30102_baseline(void) {
    int32_t baseline = 0;

    for (int i = 0; i < 32; i++)
    {
        baseline += read_ir_value();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    baseline /= 32;
    return baseline;
}

static void max30102_write_reg(uint8_t reg, uint8_t value)
{
    uint8_t data[2] = {reg, value};
    i2c_master_write_to_device(
        I2C_PORT,
        MAX30102_ADDR,
        data,
        sizeof(data),
        pdMS_TO_TICKS(100));
}

static int32_t read_ir_value(void)
{
    uint8_t reg = 0x07;
    uint8_t data[6];

    esp_err_t err = i2c_master_write_read_device(
        I2C_PORT,
        MAX30102_ADDR,
        &reg, 1,
        data, 6,
        pdMS_TO_TICKS(100));

    if (err != ESP_OK)
    {
        return -1;
    }

    int32_t ir =
        ((int32_t)data[3] << 16) |
        ((int32_t)data[4] << 8) |
        data[5];

    ir &= 0x03FFFF; // 18-bit mask (important)

    return ir;
}

void app_main(void)
{
    SSD1306_t dev;
    i2c_init();
    MAX30102_config();
    int32_t baseline = MAX30102_baseline();

    spi_master_init(
        &dev,
        CONFIG_MOSI_GPIO,
        CONFIG_SCLK_GPIO,
        CONFIG_CS_GPIO,
        CONFIG_DC_GPIO,
        CONFIG_RESET_GPIO
    );


    uint8_t part_id = 0;
    if (max30102_read(REG_PART_ID, &part_id) == ESP_OK)
    {
        printf("MAX30102 PART ID: 0x%02X\n", part_id);
    }
    else
    {
        printf("MAX30102 not responding\n");
    }

    ssd1306_init(&dev, 128, 64);
    ssd1306_clear_screen(&dev, false);
    ssd1306_contrast(&dev, 0x00);

    while (1)
    {
        int32_t ir = read_ir_value();
        printf("IR=%ld\n", ir);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    while (1)
    {
        int32_t ir = read_ir_value();
        vTaskDelay(pdMS_TO_TICKS(40));
        int32_t delta = ir - baseline;

        if (delta > IR_NO_FINGER_MAX)
        {
            printf("Found finger IR=%ld\n", ir);
            // later: start BPM task
        }
        else
        {
            printf("No finger IR=%ld\n", ir);
        }

        print_start_msg(&dev);
        if (detect_hr())
        {
            measure_hr();
        }
        ssd1306_clear_screen(&dev, false);
    }
}
