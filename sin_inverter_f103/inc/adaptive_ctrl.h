#ifndef ADAPTIVE_CTRL_H
#define ADAPTIVE_CTRL_H

#include <stdint.h>

#define ADAPT_HISTORY_LEN 4U

typedef struct {
    uint32_t v_out_mv;
    uint16_t mod_q10;
    uint32_t v_bat_mv;
} adapt_state_vec_t;

typedef struct {
    adapt_state_vec_t hist[ADAPT_HISTORY_LEN];
    uint8_t           hist_count;
    uint32_t          soft_target_mv;
    uint32_t          est_gain_mv_per_q10; // Оценка крутизны dU/dMod (мВ на 1 ед. Q10)
    uint16_t          applied_mod_q10;     // Фактически применённый Mod на прошлом полупериоде
} adaptive_ctrl_t;

void     adaptive_ctrl_init(adaptive_ctrl_t *ctrl);
void     adaptive_ctrl_reset(adaptive_ctrl_t *ctrl);
void     adaptive_ctrl_sync_hw_mod(adaptive_ctrl_t *ctrl, uint16_t actual_mod_q10);
uint16_t adaptive_ctrl_step(adaptive_ctrl_t *ctrl, uint32_t v_out_mv, uint32_t v_bat_mv);

#endif /* ADAPTIVE_CTRL_H */