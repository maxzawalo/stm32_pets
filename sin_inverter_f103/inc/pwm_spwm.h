#ifndef PWM_SPWM_H
#define PWM_SPWM_H

#include <stdint.h>

void     pwm_spwm_init(void);
uint32_t pwm_get_last_adc_sq_mean(void);
uint16_t pwm_get_last_adc_peak(void);
uint32_t pwm_get_half_cycle_seq(void);

#endif /* PWM_SPWM_H */
