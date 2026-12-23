#include "adc_dma.h"
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/adc.h>

volatile uint16_t adc_buf[2] = {0, 0};

void adc_dma_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_ADC1);

    /* PA0 (V_out) и PA1 (V_bat) в аналоговый режим */
    gpio_set_mode(GPIOA, GPIO_MODE_INPUT, GPIO_CNF_INPUT_ANALOG, GPIO0 | GPIO1);

    /* Делитель тактирования АЦП: 72 МГц / 6 = 12 МГц */
    rcc_set_adcpre(RCC_CFGR_ADCPRE_PCLK2_DIV6);

    ADC_CR1(ADC1) = 0;
    ADC_CR2(ADC1) = 0;

    /* Время выборки 55.5 тактов (~4.6 мкс) */
    adc_set_sample_time_on_all_channels(ADC1, ADC_SMPR_SMP_55DOT5CYC);

    /* Программный триггер SWSTART + разрешение внешнего триггера + включение АЦП */
    ADC_CR2(ADC1) = ADC_CR2_EXTTRIG | ADC_CR2_EXTSEL_SWSTART | ADC_CR2_ADON;

    for (volatile int i = 0; i < 5000; i++);

    ADC_SQR1(ADC1) = 0;
    ADC_SQR3(ADC1) = 0;
    ADC_CR2(ADC1) |= ADC_CR2_SWSTART;
}
