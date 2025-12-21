#ifndef MAX30102_H
#define MAX30102_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c.h"
#include "esp_err.h"

#define MAX30102_DEFAULT_ADDR 0x57

/* ========= MAX30102 registers ========= */
#define MAX30102_REG_INTR_STATUS_1 0x00
#define MAX30102_REG_INTR_STATUS_2 0x01
#define MAX30102_REG_FIFO_WR_PTR   0x04
#define MAX30102_REG_OVF_COUNTER   0x05
#define MAX30102_REG_FIFO_RD_PTR   0x06
#define MAX30102_REG_FIFO_DATA     0x07
#define MAX30102_REG_FIFO_CONFIG   0x08
#define MAX30102_REG_MODE_CONFIG   0x09
#define MAX30102_REG_SPO2_CONFIG   0x0A
#define MAX30102_REG_LED1_PA       0x0C
#define MAX30102_REG_LED2_PA       0x0D

typedef struct {
    i2c_port_t port;
    uint8_t addr;
} max30102_t;

esp_err_t max30102_init(max30102_t *dev, i2c_port_t port, uint8_t addr);

bool max30102_read_sample(max30102_t *dev, int32_t *red, int32_t *ir);
bool max30102_read_temperature(max30102_t *dev, float *temp_c);

void max30102_fifo_clear(max30102_t *dev);

void max30102_config_hr(max30102_t *dev);
void max30102_config_spo2(max30102_t *dev);

#endif
