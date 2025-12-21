#include "max30102.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static esp_err_t max30102_read_reg(max30102_t *dev, uint8_t reg, uint8_t *value)
{
    return i2c_master_write_read_device(
        dev->port, dev->addr,
        &reg, 1,
        value, 1,
        pdMS_TO_TICKS(100));
}

static esp_err_t max30102_write_reg(max30102_t *dev, uint8_t reg, uint8_t value)
{
    uint8_t data[2] = {reg, value};
    return i2c_master_write_to_device(
        dev->port, dev->addr,
        data, sizeof(data),
        pdMS_TO_TICKS(100));
}

esp_err_t max30102_init(max30102_t *dev, i2c_port_t port, uint8_t addr)
{
    if (!dev)
        return ESP_ERR_INVALID_ARG;

    dev->port = port;
    dev->addr = addr;
    return ESP_OK;
}

bool max30102_read_sample(max30102_t *dev, int32_t *red, int32_t *ir)
{
    uint8_t reg = MAX30102_REG_FIFO_DATA;
    uint8_t d[6];

    if (i2c_master_write_read_device(
            dev->port, dev->addr,
            &reg, 1, d, sizeof(d),
            pdMS_TO_TICKS(100)) != ESP_OK)
        return false;

    int32_t led1 = ((((int32_t)d[0] << 16) | ((int32_t)d[1] << 8) | d[2]) & 0x03FFFF);
    int32_t led2 = ((((int32_t)d[3] << 16) | ((int32_t)d[4] << 8) | d[5]) & 0x03FFFF);

    *ir = led1;  // LED1 = IR in SpO2 mode
    *red = led2; // LED2 = RED
    return true;
}

bool max30102_read_temperature(max30102_t *dev, float *temp_c)
{
    (void)max30102_write_reg(dev, 0x21, 0x01); // start conversion
    vTaskDelay(pdMS_TO_TICKS(30));

    uint8_t tint_raw, tfrac_raw;
    if (max30102_read_reg(dev, 0x1F, &tint_raw) != ESP_OK)
        return false;
    if (max30102_read_reg(dev, 0x20, &tfrac_raw) != ESP_OK)
        return false;

    int8_t tint = (int8_t)tint_raw;
    *temp_c = tint + (tfrac_raw & 0x0F) * 0.0625f;
    return true;
}

void max30102_fifo_clear(max30102_t *dev)
{
    (void)max30102_write_reg(dev, MAX30102_REG_FIFO_WR_PTR, 0x00);
    (void)max30102_write_reg(dev, MAX30102_REG_OVF_COUNTER, 0x00);
    (void)max30102_write_reg(dev, MAX30102_REG_FIFO_RD_PTR, 0x00);

    uint8_t tmp;
    (void)max30102_read_reg(dev, MAX30102_REG_INTR_STATUS_1, &tmp);
    (void)max30102_read_reg(dev, MAX30102_REG_INTR_STATUS_2, &tmp);
}

void max30102_config_hr(max30102_t *dev)
{
    (void)max30102_write_reg(dev, MAX30102_REG_MODE_CONFIG, 0x40);
    vTaskDelay(pdMS_TO_TICKS(50));

    (void)max30102_write_reg(dev, MAX30102_REG_MODE_CONFIG, 0x03); // SpO2 mode (6-byte FIFO)
    (void)max30102_write_reg(dev, MAX30102_REG_FIFO_CONFIG, 0x40); // SMP_AVE=4 (bits 7:5)
    (void)max30102_write_reg(dev, MAX30102_REG_SPO2_CONFIG, 0x27); // 100sps, PW=411us

    (void)max30102_write_reg(dev, MAX30102_REG_LED1_PA, 0x1F); // IR on
    (void)max30102_write_reg(dev, MAX30102_REG_LED2_PA, 0x00); // RED off

    max30102_fifo_clear(dev);
}

void max30102_config_spo2(max30102_t *dev)
{
    (void)max30102_write_reg(dev, MAX30102_REG_MODE_CONFIG, 0x40);
    vTaskDelay(pdMS_TO_TICKS(50));

    (void)max30102_write_reg(dev, MAX30102_REG_MODE_CONFIG, 0x03);
    (void)max30102_write_reg(dev, MAX30102_REG_FIFO_CONFIG, 0x40);
    (void)max30102_write_reg(dev, MAX30102_REG_SPO2_CONFIG, 0x27);

    (void)max30102_write_reg(dev, MAX30102_REG_LED1_PA, 0x1F); // IR
    (void)max30102_write_reg(dev, MAX30102_REG_LED2_PA, 0x1F); // RED

    max30102_fifo_clear(dev);
}
