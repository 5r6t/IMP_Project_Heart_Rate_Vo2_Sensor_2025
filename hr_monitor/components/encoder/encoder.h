#ifndef ENCODER
#define ENCODER

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/gpio.h"

typedef struct {
    gpio_num_t pin_clk;
    gpio_num_t pin_dt;
    gpio_num_t pin_sw;

    bool pullup_enable;            // enable internal pullups on all 3 pins
    bool step_on_falling_edge;     // match your original behavior (true recommended)
    bool invert_direction;         // flip +1/-1 if wiring feels reversed

    bool button_active_low;        // typical encoder switch is active-low
    uint32_t button_debounce_ms;   // typical 200-400ms
} encoder_config_t;

typedef struct {
    encoder_config_t cfg;

    int last_clk_level;

    int last_btn_level;
    int64_t last_btn_time_ms;
} encoder_t;

esp_err_t encoder_init(encoder_t *enc, const encoder_config_t *cfg);

/**
 * Returns -1, 0, +1 based on one detent step 
 * Call this frequently from a task loop.
 */
int encoder_get_delta(encoder_t *enc);

/**
 * Returns true once per press (debounced).
 * Uses esp_timer internally for timing.
 */
bool encoder_button_pressed(encoder_t *enc);

#endif
