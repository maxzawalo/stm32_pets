#include "inverter_config.h"
#include "adaptive_ctrl.h"
#include "adc_dma.h"
#include "pwm_spwm.h"
#include "uart_telemetry.h"

#include <libopencm3/stm32/rcc.h>
#include <FreeRTOS.h>
#include <task.h>
#include <stdint.h>

#define FAULT_CODE_NONE     0U
#define FAULT_CODE_OVERVOLT 1U
#define FAULT_CODE_LOW_BAT  2U

inverter_state_t inv_state = {
    .mod_q10       = MOD_Q10_INIT,
    .enable        = 1U,
    .fault_code    = FAULT_CODE_NONE,
    .v_out_rms_mv  = 0U,
    .v_out_peak_mv = 0U,
    .v_bat_mv      = V_BAT_INIT_DEFAULT_MV
};

static uint32_t isqrt32(uint32_t n)
{
    uint32_t root = 0U;
    uint32_t bit  = 1UL << 30;

    while (bit > n) {
        bit >>= 2;
    }
    while (bit != 0U) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

static void trigger_fault(adaptive_ctrl_t *ctrl, uint8_t code,
                          uint32_t *fault_timer_ms, uint8_t *ov_confirm_cnt, uint8_t *clean_vout_cnt)
{
    inv_state.enable     = 0U;
    inv_state.fault_code = code;
    inv_state.mod_q10    = 0U;
    adaptive_ctrl_reset(ctrl);
    *fault_timer_ms      = 0U;
    *ov_confirm_cnt      = 0U;
    *clean_vout_cnt      = 0U;
}

static void task_control(void *pvParameters)
{
    (void)pvParameters;

    adaptive_ctrl_t ctrl;
    adaptive_ctrl_init(&ctrl);

    uint32_t fault_timer_ms = 0U;
    uint16_t retry_count    = 0U;
    uint8_t  ov_confirm_cnt = 0U;
    uint8_t  clean_vout_cnt = 0U;
    uint32_t last_seq       = pwm_get_half_cycle_seq();

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(2));

        uint32_t cur_seq = pwm_get_half_cycle_seq();
        if (cur_seq == last_seq) {
            continue;
        }
        last_seq = cur_seq;

        /* 1. Обновление RMS и Peak по завершённому полупериоду (10 мс) */
        uint32_t rms_adc  = isqrt32(pwm_get_last_adc_sq_mean());
        uint16_t peak_adc = pwm_get_last_adc_peak();

        inv_state.v_out_rms_mv  = (uint32_t)(((uint64_t)rms_adc  * V_OUT_FULL_SCALE_MV) / ADC_MAX_VAL);
        inv_state.v_out_peak_mv = (uint32_t)(((uint64_t)peak_adc * V_OUT_FULL_SCALE_MV) / ADC_MAX_VAL);

        /* 2. Обновление напряжения АКБ */
        uint32_t bat_adc = adc_buf[1];
        if (bat_adc > 0U) {
            inv_state.v_bat_mv = (uint32_t)(((uint64_t)bat_adc * V_BAT_FULL_SCALE_MV) / ADC_MAX_VAL);
        }

        /* 3. Защита по низкому заряду АКБ */
        if (inv_state.enable &&
            inv_state.v_bat_mv > VBAT_PRESENT_MIN_MV &&
            inv_state.v_bat_mv < VBAT_LOW_LIMIT_MV) {
            trigger_fault(&ctrl, FAULT_CODE_LOW_BAT,
                          &fault_timer_ms, &ov_confirm_cnt, &clean_vout_cnt);
        }

        /* 4. Адаптивный векторный контур стабилизации */
        if (inv_state.enable) {
            adaptive_ctrl_sync_hw_mod(&ctrl, inv_state.mod_q10);
            inv_state.mod_q10 = adaptive_ctrl_step(&ctrl, inv_state.v_out_rms_mv, inv_state.v_bat_mv);

            /* Защита от перенапряжения */
            if (inv_state.v_out_rms_mv > OVERVOLTAGE_LIMIT_MV) {
                ov_confirm_cnt++;
                if (ov_confirm_cnt >= OV_CONFIRM_TICKS ||
                    inv_state.v_out_rms_mv > OV_INSTANT_LIMIT_MV) {
                    trigger_fault(&ctrl, FAULT_CODE_OVERVOLT,
                                  &fault_timer_ms, &ov_confirm_cnt, &clean_vout_cnt);
                }
            } else {
                ov_confirm_cnt = 0U;
            }
        } else {
            /* 5. Автоперезапуск после аварии */
            fault_timer_ms += CTRL_LOOP_DT_MS;

            if (inv_state.v_out_rms_mv < RESTART_MAX_VOUT_MV) {
                if (clean_vout_cnt < 255U) {
                    clean_vout_cnt++;
                }
            } else {
                clean_vout_cnt = 0U;
            }

            if (fault_timer_ms >= FAULT_RETRY_DELAY_MS &&
                clean_vout_cnt >= RESTART_CLEAN_TICKS &&
                retry_count < MAX_FAULT_RETRIES) {

                uint8_t bat_ok = (inv_state.v_bat_mv <= VBAT_PRESENT_MIN_MV) ||
                                 (inv_state.v_bat_mv >= (VBAT_LOW_LIMIT_MV + VBAT_RESTART_HYST_MV));

                if (bat_ok) {
                    retry_count++;
                    fault_timer_ms       = 0U;
                    ov_confirm_cnt       = 0U;
                    clean_vout_cnt       = 0U;
                    inv_state.fault_code = FAULT_CODE_NONE;
                    adaptive_ctrl_reset(&ctrl);
                    inv_state.mod_q10    = MOD_Q10_INIT;
                    inv_state.enable     = 1U;
                }
            }
        }
    }
}

static void task_uart(void *pvParameters)
{
    (void)pvParameters;
    uart_send_string("FREERTOS TASK_UART STARTED!\r\n");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(UART_TELEMETRY_DT_MS));
        uart_telemetry_send(&inv_state);
    }
}

int main(void)
{
    rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);

    adc_dma_init();
    pwm_spwm_init();
    uart_telemetry_init();

    uart_send_string("INVERTER BOOT OK\r\n");
    uart_send_string("STEP 1: Creating tasks...\r\n");

    xTaskCreate(task_control, "CTRL", 256, NULL, tskIDLE_PRIORITY + 2, NULL);
    xTaskCreate(task_uart,    "UART", 256, NULL, tskIDLE_PRIORITY + 1, NULL);

    uart_send_string("STEP 2: Starting scheduler...\r\n");
    vTaskStartScheduler();

    while (1) {}
    return 0;
}
