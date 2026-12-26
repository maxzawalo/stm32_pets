#ifndef ADC_DMA_H
#define ADC_DMA_H

#include <stdint.h>

#define ADC_CH_COUNT 4

extern volatile uint16_t adc_buf[ADC_CH_COUNT];

void adc_dma_init(void);
uint16_t adc_read_channel(uint8_t channel);
void adc_read_all(void);

#endif
