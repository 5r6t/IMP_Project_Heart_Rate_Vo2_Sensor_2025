#include "encoder.h"

#include "esp_timer.h"
#include "driver/gpio.h"

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

esp_err_t encoder_init(encoder_t *enc, const encoder_config_t *cfg)
{
    if (!enc || !cfg)
        return ESP_ERR_INVALID_ARG;

    enc->cfg = *cfg;

    gpio_config_t io = {
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = cfg->pullup_enable ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
        .pin_bit_mask = (1ULL << cfg->pin_clk) | (1ULL << cfg->pin_dt) | (1ULL << cfg->pin_sw),
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK)
        return err;

    enc->last_clk_level = gpio_get_level(cfg->pin_clk);

    enc->last_btn_level = gpio_get_level(cfg->pin_sw);
    enc->last_btn_time_ms = 0;

    return ESP_OK;
}

int encoder_get_delta(encoder_t *enc)
{
    int clk = gpio_get_level(enc->cfg.pin_clk);
    int dt = gpio_get_level(enc->cfg.pin_dt);

    int delta = 0;

    if (enc->cfg.step_on_falling_edge)
    {
        // act only on falling edge: last=1, now=0
        if (enc->last_clk_level == 1 && clk == 0)
        {
            delta = (dt == 1) ? +1 : -1;
        }
    }
    else
    {
        // rising edge: last=0, now=1
        if (enc->last_clk_level == 0 && clk == 1)
        {
            delta = (dt == 1) ? +1 : -1;
        }
    }

    enc->last_clk_level = clk;

    if (enc->cfg.invert_direction)
        delta = -delta;
    return delta;
}

bool encoder_button_pressed(encoder_t *enc)
{
    int level = gpio_get_level(enc->cfg.pin_sw);
    int64_t t = now_ms();

    const int pressed_level = enc->cfg.button_active_low ? 0 : 1;
    const int released_level = enc->cfg.button_active_low ? 1 : 0;

    // "pressed" event: released -> pressed, with debounce
    if (enc->last_btn_level == released_level && level == pressed_level)
    {
        if ((t - enc->last_btn_time_ms) > (int64_t)enc->cfg.button_debounce_ms)
        {
            enc->last_btn_time_ms = t;
            enc->last_btn_level = level;
            return true;
        }
    }

    enc->last_btn_level = level;
    return false;
}
