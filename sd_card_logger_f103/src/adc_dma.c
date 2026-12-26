#include "adc_dma.h"
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/adc.h>

volatile uint16_t adc_buf[ADC_CH_COUNT] = {0};

/* Каналы: 0 (PA0), 1 (PA1), 3 (PA3), 8 (PB0) */
static const uint8_t adc_channels[ADC_CH_COUNT] = {0, 1, 3, 8};

void adc_dma_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_GPIOB);
    rcc_periph_clock_enable(RCC_ADC1);

    /* PA0, PA1, PA3 -> аналоговый вход */
    gpio_set_mode(GPIOA, GPIO_MODE_INPUT, GPIO_CNF_INPUT_ANALOG, GPIO0 | GPIO1 | GPIO3);
    /* PB0 -> аналоговый вход (ADC1_IN8) */
    gpio_set_mode(GPIOB, GPIO_MODE_INPUT, GPIO_CNF_INPUT_ANALOG, GPIO0);

    rcc_set_adcpre(RCC_CFGR_ADCPRE_PCLK2_DIV6);
    adc_power_off(ADC1);
    adc_disable_scan_mode(ADC1);
    adc_set_single_conversion_mode(ADC1);
    adc_disable_external_trigger_regular(ADC1);
    adc_set_right_aligned(ADC1);
    adc_set_sample_time_on_all_channels(ADC1, ADC_SMPR_SMP_55DOT5CYC);

    adc_power_on(ADC1);
}

uint16_t adc_read_channel(uint8_t channel)
{
    uint8_t ch[1] = {channel};
    adc_set_regular_sequence(ADC1, 1, ch);
    adc_start_conversion_direct(ADC1);

    uint32_t timeout = 10000;
    while (!adc_eoc(ADC1) && (--timeout));

    return (uint16_t)adc_read_regular(ADC1);
}

void adc_read_all(void)
{
    for (uint8_t i = 0; i < ADC_CH_COUNT; i++) {
        adc_buf[i] = adc_read_channel(adc_channels[i]);
    }
}
