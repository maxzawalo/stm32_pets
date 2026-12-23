#include "adaptive_ctrl.h"
#include "inverter_config.h"

/* Крутизна характеристики (мВ на 1 ед. Q10):
 * В зоне хх (Mod <= 34%) шаг сильно демпфирован (2400 мВ/Q10) из-за медленного разряда C1 на 33 кОм.
 * В зоне нагрузки (Mod >= 45%) шаг жёсткий и быстрый (320 мВ/Q10) для мгновенной реакции 480 <-> 240 Ом. */
#define GAIN_AT_IDLE_MV_PER_Q10     2400U
#define GAIN_AT_LOAD_MV_PER_Q10     320U

/* Лимиты шага в силовой зоне (нагрузка 480 / 240 Ом) */
#define MAX_STEP_UP_LOAD_Q10        180     // +17.5% за 10 мс
#define MAX_STEP_DOWN_LOAD_Q10      -320    // -31.2% за 10 мс (мгновенный сброс с 90% / 62% на 30%)

/* Лимиты шага в зоне холостого хода (Mod < 35%), чтобы C1 не раскачивался */
#define MAX_STEP_IDLE_Q10           22      // +-2.1% за 10 мс

static uint16_t clamp_u16(int32_t val, uint16_t min_v, uint16_t max_v)
{
    if (val < (int32_t)min_v) return min_v;
    if (val > (int32_t)max_v) return max_v;
    return (uint16_t)val;
}

void adaptive_ctrl_init(adaptive_ctrl_t *ctrl)
{
    adaptive_ctrl_reset(ctrl);
}

void adaptive_ctrl_reset(adaptive_ctrl_t *ctrl)
{
    ctrl->hist_count          = 0U;
    ctrl->soft_target_mv      = 0U;
    ctrl->est_gain_mv_per_q10 = GAIN_AT_IDLE_MV_PER_Q10;
    ctrl->applied_mod_q10     = MOD_Q10_INIT;
}

void adaptive_ctrl_sync_hw_mod(adaptive_ctrl_t *ctrl, uint16_t actual_mod_q10)
{
    if (actual_mod_q10 < ctrl->applied_mod_q10) {
        ctrl->applied_mod_q10 = actual_mod_q10;
        if (ctrl->hist_count > 0U) {
            ctrl->hist[0].mod_q10 = actual_mod_q10;
        }
    }
}

static void push_history(adaptive_ctrl_t *ctrl, uint32_t v_out_mv, uint16_t mod_q10, uint32_t v_bat_mv)
{
    for (uint8_t i = ADAPT_HISTORY_LEN - 1U; i > 0U; i--) {
        ctrl->hist[i] = ctrl->hist[i - 1U];
    }
    ctrl->hist[0].v_out_mv = v_out_mv;
    ctrl->hist[0].mod_q10  = mod_q10;
    ctrl->hist[0].v_bat_mv = v_bat_mv;

    if (ctrl->hist_count < ADAPT_HISTORY_LEN) {
        ctrl->hist_count++;
    }
}

static uint32_t estimate_current_gain(uint16_t current_mod_q10)
{
    const uint32_t mod_idle = PCT_TO_MOD_Q10(34U);
    const uint32_t mod_load = PCT_TO_MOD_Q10(50U);

    if (current_mod_q10 <= mod_idle) {
        return GAIN_AT_IDLE_MV_PER_Q10;
    }
    if (current_mod_q10 >= mod_load) {
        return GAIN_AT_LOAD_MV_PER_Q10;
    }

    uint32_t span_mod  = mod_load - mod_idle;
    uint32_t span_gain = GAIN_AT_IDLE_MV_PER_Q10 - GAIN_AT_LOAD_MV_PER_Q10;
    uint32_t delta_mod = (uint32_t)current_mod_q10 - mod_idle;

    return GAIN_AT_IDLE_MV_PER_Q10 - ((delta_mod * span_gain) / span_mod);
}

uint16_t adaptive_ctrl_step(adaptive_ctrl_t *ctrl, uint32_t v_out_mv, uint32_t v_bat_mv)
{
    /* 1. Плавный подъём уставки до 220 В за ~110 мс */
    if (ctrl->soft_target_mv < TARGET_V_RMS_MV) {
        ctrl->soft_target_mv += SOFT_START_STEP_MV;
        if (ctrl->soft_target_mv > TARGET_V_RMS_MV) {
            ctrl->soft_target_mv = TARGET_V_RMS_MV;
        }
    }

    if (ctrl->hist_count == 0U) {
        uint16_t start_mod = MOD_Q10_INIT;
        push_history(ctrl, v_out_mv, start_mod, v_bat_mv);
        ctrl->applied_mod_q10 = start_mod;
        return start_mod;
    }

    uint16_t prev_mod = ctrl->applied_mod_q10;
    uint32_t prev_bat = ctrl->hist[0].v_bat_mv;

    push_history(ctrl, v_out_mv, prev_mod, v_bat_mv);

    /* 2. Упреждающая компенсация изменения напряжения АКБ */
    uint32_t base_mod = prev_mod;
    if (v_bat_mv > VBAT_PRESENT_MIN_MV && prev_bat > VBAT_PRESENT_MIN_MV && v_bat_mv != prev_bat) {
        base_mod = ((uint64_t)base_mod * (uint64_t)prev_bat) / (uint64_t)v_bat_mv;
    }

    /* 3. Расчёт шага по ошибке напряжения с учётом зоны работы (хх или нагрузка) */
    uint32_t gain_mv_per_q10 = estimate_current_gain((uint16_t)base_mod);
    ctrl->est_gain_mv_per_q10 = gain_mv_per_q10;

    int32_t error_mv = (int32_t)ctrl->soft_target_mv - (int32_t)v_out_mv;
    int32_t step_mod = (error_mv * 3) / (int32_t)(gain_mv_per_q10 * 4U);

    /* 4. Ограничение шага: в зоне хх (< 35%) мягко +-2.1%, под нагрузкой — мгновенный бросок/сброс */
    if (base_mod < PCT_TO_MOD_Q10(35U)) {
        if (step_mod > MAX_STEP_IDLE_Q10) {
            step_mod = MAX_STEP_IDLE_Q10;
        } else if (step_mod < -MAX_STEP_IDLE_Q10) {
            step_mod = -MAX_STEP_IDLE_Q10;
        }
    } else {
        if (step_mod > MAX_STEP_UP_LOAD_Q10) {
            step_mod = MAX_STEP_UP_LOAD_Q10;
        } else if (step_mod < MAX_STEP_DOWN_LOAD_Q10) {
            step_mod = MAX_STEP_DOWN_LOAD_Q10;
        }
    }

    /* Точная доводка до 220.0 В с шагом +-1 ед. Q10 при ошибке > 0.6 В */
    if (step_mod == 0) {
        if (error_mv > 600) {
            step_mod = 1;
        } else if (error_mv < -600) {
            step_mod = -1;
        }
    }

    int32_t next_mod = (int32_t)base_mod + step_mod;
    uint16_t clamped_mod = clamp_u16(next_mod, MOD_Q10_MIN, MOD_Q10_MAX);

    ctrl->applied_mod_q10 = clamped_mod;
    return clamped_mod;
}