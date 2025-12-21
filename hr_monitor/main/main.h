#ifndef MAIN_H
#define MAIN_H

/* ========== Pins / HW ========= */

#define I2C_PORT I2C_NUM_0
#define SDA_GPIO 21
#define SCL_GPIO 22

#define ENC_CLK_GPIO 25
#define ENC_DT_GPIO 26
#define ENC_SW_GPIO 27

/* ========= Sampling ========= */

#define SAMPLE_PERIOD_MS 10 // 100 Hz

/* ========= BPM / DSP (simple peak detect) ========= */

#define DC_ALPHA 0.90f
#define PEAK_THRESHOLD 300

#define MIN_BPM 40
#define MAX_BPM 180
#define REFRACTORY_MS 600
#define SIGNAL_SETTLE_MS 1000
#define BPM_AVG_SIZE 4

/* ========= Proximity detection ========= */
// based on observations, may vary
#define IR_PROXIMITY_CLOSE 70000
#define IR_PROXIMITY_FAR 30000
#define FINGER_STABLE_SAMPLES 5

/* ========= UI / Modes ========= */

enum
{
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

#endif
