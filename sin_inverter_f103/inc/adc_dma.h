#ifndef ADC_DMA_H
#define ADC_DMA_H

#include <stdint.h>

/*
 * Массив в оперативной памяти, куда контроллер DMA непрерывно
 * и без участия процессора складывает свежие результаты АЦП:
 *   adc_buf[0] -> канал 0 (PA0): выходное напряжение с делителя 400В -> 3.3В
 *   adc_buf[1] -> канал 1 (PA1): напряжение аккумулятора 12В
 */
extern volatile uint16_t adc_buf[2];

void adc_dma_init(void);

#endif /* ADC_DMA_H */