#include "spo2_algorithm.h"

#include <math.h>
#include <string.h>

#define SPO2_BUF_LEN 100
#define SPO2_UPDATE_STEP 25
#define SPO2_DECIM_FACTOR 4 // 100sps -> 25sps

static uint32_t ir_buf[SPO2_BUF_LEN];
static uint32_t red_buf[SPO2_BUF_LEN];
static int buf_fill = 0;
static int step_fill = 0;

static int32_t spo2_val = -999;
static int8_t spo2_ok = 0;

static bool spo2_window_full = false;
static int spo2_decim = 0;

static void spo2_buf_reset(void)
{
    buf_fill = 0;
    step_fill = 0;
    spo2_window_full = false;
    spo2_decim = 0;
}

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

void spo2_algo_reset(void)
{
    spo2_buf_reset();
    spo2_val = -999;
    spo2_ok = 0;
}

bool spo2_algo_update_100sps(uint32_t ir, uint32_t red, int32_t *spo2_out, int8_t *spo2_valid)
{
    spo2_decim++;
    if (spo2_decim >= SPO2_DECIM_FACTOR)
        spo2_decim = 0;

    if (spo2_decim != 0)
        return false;

    spo2_buf_push_25sps(ir, red);

    if (spo2_window_full && step_fill == 0)
    {
        spo2_compute_simple();
        if (spo2_out)
            *spo2_out = spo2_val;
        if (spo2_valid)
            *spo2_valid = spo2_ok;
        return true;
    }

    return false;
}
