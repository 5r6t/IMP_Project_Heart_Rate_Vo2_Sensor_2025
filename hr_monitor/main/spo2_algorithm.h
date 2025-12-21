#ifndef SPO2_ALGORITHM_H
#define SPO2_ALGORITHM_H

#include <stdbool.h>
#include <stdint.h>

void spo2_algo_reset(void);
bool spo2_algo_update_100sps(uint32_t ir, uint32_t red, int32_t *spo2_out, int8_t *spo2_valid);

void maxim_heart_rate_and_oxygen_saturation(
    uint32_t *pun_ir_buffer, int32_t n_ir_buffer_length,
    uint32_t *pun_red_buffer,
    int32_t *pn_spo2, int8_t *pch_spo2_valid,
    int32_t *pn_heart_rate, int8_t *pch_hr_valid);

#endif
