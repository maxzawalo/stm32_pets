#include "inverter_config.h"
#include "pwm_spwm.h"
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/timer.h>
#include <libopencm3/stm32/adc.h>
#include <libopencm3/cm3/nvic.h>
#include <math.h>
#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define TIM1_PERIOD_TICKS (PWM_ARR * 2U)
#define MAX_DUTY_TICKS    (((uint32_t)TIM1_PERIOD_TICKS * MOD_Q10_MAX) >> MOD_Q10_SCALE_BITS)

extern volatile uint16_t adc_buf[2];

static uint16_t sine_table[SINE_SAMPLES];
static volatile uint16_t active_mod_q10  = MOD_Q10_INIT;
static volatile uint32_t half_sq_mean[2] = {0U, 0U};
static volatile uint16_t half_peak[2]    = {0U, 0U};
static volatile uint32_t half_cycle_seq  = 0U;

uint32_t pwm_get_last_adc_sq_mean(void)
{
    uint32_t m0 = half_sq_mean[0];
    uint32_t m1 = half_sq_mean[1];
    return (m0 >= m1) ? m0 : m1;
}

uint16_t pwm_get_last_adc_peak(void)
{
    uint16_t p0 = half_peak[0];
    uint16_t p1 = half_peak[1];
    return (p0 >= p1) ? p0 : p1;
}

uint32_t pwm_get_half_cycle_seq(void)
{
    return half_cycle_seq;
}

static void generate_sine_table(void)
{
    for (uint16_t i = 0U; i < SINE_SAMPLES; i++) {
        float angle = (2.0f * (float)M_PI * (float)i) / (float)SINE_SAMPLES;
        float s = sinf(angle);
        if (s < 0.0f) {
            s = -s;
        }
        sine_table[i] = (uint16_t)(s * (float)TIM1_PERIOD_TICKS + 0.5f);
    }
}

void pwm_spwm_init(void)
{
    generate_sine_table();

    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_TIM1);

    gpio_set_mode(GPIOA, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL, GPIO8 | GPIO9);

    rcc_periph_reset_pulse(RST_TIM1);

    timer_set_mode(TIM1, TIM_CR1_CKD_CK_INT, TIM_CR1_CMS_EDGE, TIM_CR1_DIR_UP);
    timer_set_prescaler(TIM1, 0U);
    timer_set_period(TIM1, TIM1_PERIOD_TICKS);
    timer_set_repetition_counter(TIM1, 0U);

    timer_enable_preload(TIM1);

    timer_set_oc_mode(TIM1, TIM_OC1, TIM_OCM_PWM1);
    timer_set_oc_mode(TIM1, TIM_OC2, TIM_OCM_PWM1);

    timer_set_oc_polarity_low(TIM1, TIM_OC1);
    timer_set_oc_polarity_low(TIM1, TIM_OC2);

    timer_enable_oc_preload(TIM1, TIM_OC1);
    timer_enable_oc_preload(TIM1, TIM_OC2);

    timer_set_oc_value(TIM1, TIM_OC1, 0U);
    timer_set_oc_value(TIM1, TIM_OC2, 0U);

    timer_generate_event(TIM1, TIM_EGR_UG);
    timer_clear_flag(TIM1, TIM_SR_UIF);

    timer_enable_oc_output(TIM1, TIM_OC1);
    timer_enable_oc_output(TIM1, TIM_OC2);
    timer_enable_break_main_output(TIM1);

    nvic_set_priority(NVIC_TIM1_UP_IRQ, 0x00);
    nvic_enable_irq(NVIC_TIM1_UP_IRQ);
    timer_enable_irq(TIM1, TIM_DIER_UIE);

    timer_enable_counter(TIM1);
}

void tim1_up_isr(void)
{
    if (!timer_get_flag(TIM1, TIM_SR_UIF)) {
        return;
    }
    timer_clear_flag(TIM1, TIM_SR_UIF);

    static uint16_t sample_idx       = 0U;
    static uint32_t sq_sum_adc       = 0U;
    static uint16_t sq_samples       = 0U;
    static uint16_t cur_peak_adc     = 0U;
    static uint8_t  cur_ch           = 0U;
    static uint8_t  half_cycle_clamp = 0U;

    /* 1. Чтение результата предыдущего преобразования АЦП */
    if (ADC_SR(ADC1) & ADC_SR_EOC) {
        adc_buf[cur_ch] = (uint16_t)ADC_DR(ADC1);
    }

    /* 2. Накопление квадратов и поиск амплитуды за полупериод */
    uint32_t v_sample = adc_buf[0];
    if (v_sample > cur_peak_adc) {
        cur_peak_adc = (uint16_t)v_sample;
    }
    sq_sum_adc += v_sample * v_sample;
    sq_samples++;

    /* 3. На границе полупериода фиксируем замеры V_out и переключаем АЦП на V_bat */
    if (sample_idx == 0U || sample_idx == (SINE_SAMPLES / 2U)) {
        uint8_t finished_half = (sample_idx == 0U) ? 1U : 0U;
        if (sq_samples > 0U) {
            half_sq_mean[finished_half] = sq_sum_adc / sq_samples;
            half_peak[finished_half]    = cur_peak_adc;
        }
        sq_sum_adc       = 0U;
        sq_samples       = 0U;
        cur_peak_adc     = 0U;
        half_cycle_clamp = 0U;
        half_cycle_seq++;
        cur_ch           = 1U;
    } else {
        cur_ch           = 0U;
    }

    ADC_SQR3(ADC1) = cur_ch;
    ADC_CR2(ADC1) |= ADC_CR2_SWSTART;

    /* 4. Защита при отключении / аварии */
    if (!inv_state.enable) {
        timer_set_oc_value(TIM1, TIM_OC1, 0U);
        timer_set_oc_value(TIM1, TIM_OC2, 0U);
        active_mod_q10   = MOD_Q10_INIT;
        half_cycle_clamp = 0U;

        sample_idx++;
        if (sample_idx >= SINE_SAMPLES) {
            sample_idx = 0U;
        }
        return;
    }

    /* 5. Аппаратный перехват сброса нагрузки в прерывании 20 кГц (пик > 335 В) */
    uint16_t mod = inv_state.mod_q10;
    if (mod > MOD_Q10_MAX) {
        mod = MOD_Q10_MAX;
    }
    if (adc_buf[0] >= CYCLE_CLAMP_ADC_VAL) {
        if (!half_cycle_clamp) {
            mod = (uint16_t)((mod * 3U) >> 2U); // Мгновенно урезаем Mod на 25%
            if (mod < MOD_Q10_MIN) {
                mod = MOD_Q10_MIN;
            }
            inv_state.mod_q10 = mod;
            active_mod_q10    = mod;
            half_cycle_clamp  = 1U;
        }
    } else if (sample_idx == 0U || sample_idx == (SINE_SAMPLES / 2U) || mod < active_mod_q10) {
        active_mod_q10 = mod;
    }

    /* 6. Формирование SPWM */
    uint32_t duty = 0U;
    if (!half_cycle_clamp) {
        duty = ((uint32_t)sine_table[sample_idx] * (uint32_t)active_mod_q10) >> MOD_Q10_SCALE_BITS;
        if (duty > MAX_DUTY_TICKS) {
            duty = MAX_DUTY_TICKS;
        }
    }

    if (sample_idx < (SINE_SAMPLES / 2U)) {
        timer_set_oc_value(TIM1, TIM_OC1, duty);
        timer_set_oc_value(TIM1, TIM_OC2, 0U);
    } else {
        timer_set_oc_value(TIM1, TIM_OC1, 0U);
        timer_set_oc_value(TIM1, TIM_OC2, duty);
    }

    sample_idx++;
    if (sample_idx >= SINE_SAMPLES) {
        sample_idx = 0U;
    }
}
