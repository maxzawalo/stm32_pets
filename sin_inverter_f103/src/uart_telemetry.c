#include "uart_telemetry.h"
#include "inverter_config.h"
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/usart.h>
#include <stdio.h>

void uart_puts(const char *s)
{
    while (*s) {
        usart_send_blocking(USART2, (uint16_t)(*s++));
    }
}

void uart_telemetry_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_USART2);

    /* PA9 -> USART2_TX */
    gpio_set_mode(GPIOA, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL, GPIO9);

    usart_set_baudrate(USART2, 115200);
    usart_set_databits(USART2, 8);
    usart_set_stopbits(USART2, USART_STOPBITS_1);
    usart_set_mode(USART2, USART_MODE_TX);
    usart_set_parity(USART2, USART_PARITY_NONE);
    usart_set_flow_control(USART2, USART_FLOWCONTROL_NONE);

    usart_enable(USART2);
}

void uart_telemetry_send(const inverter_state_t *st)
{
    char buf[128];

    uint32_t v_rms_int  = st->v_out_rms_mv / 1000U;
    uint32_t v_rms_dec  = (st->v_out_rms_mv % 1000U) / 100U;

    uint32_t v_pk_int   = st->v_out_peak_mv / 1000U;
    uint32_t v_pk_dec   = (st->v_out_peak_mv % 1000U) / 100U;

    uint32_t mod_perm   = ((uint32_t)st->mod_q10 * 1000U) >> MOD_Q10_SCALE_BITS;
    uint32_t mod_int    = mod_perm / 10U;
    uint32_t mod_dec    = mod_perm % 10U;

    uint32_t v_bat_int  = st->v_bat_mv / 1000U;
    uint32_t v_bat_dec  = (st->v_bat_mv % 1000U) / 10U;

    const char *state_str = "RUN";
    if (!st->enable) {
        if (st->fault_code == 1U) {
            state_str = "FAULT_OVERVOLT";
        } else if (st->fault_code == 2U) {
            state_str = "FAULT_LOW_BAT";
        } else {
            state_str = "STOP";
        }
    }

    snprintf(buf, sizeof(buf),
             "V_out: %lu.%lu V (Peak: %lu.%lu V) | Mod: %lu.%lu%% | V_bat: %lu.%02lu V | State: %s\r\n",
             (unsigned long)v_rms_int, (unsigned long)v_rms_dec,
             (unsigned long)v_pk_int,  (unsigned long)v_pk_dec,
             (unsigned long)mod_int,   (unsigned long)mod_dec,
             (unsigned long)v_bat_int, (unsigned long)v_bat_dec,
             state_str);

    uart_puts(buf);
}
