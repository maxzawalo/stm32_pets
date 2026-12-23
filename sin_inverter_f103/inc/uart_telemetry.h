#ifndef UART_TELEMETRY_H
#define UART_TELEMETRY_H

#include "inverter_config.h"

void uart_telemetry_init(void);
void uart_puts(const char *s);
void uart_telemetry_send(const inverter_state_t *st);

/* Совместимость с вызовами в main.c */
#define uart_send_string(s) uart_puts(s)

#endif /* UART_TELEMETRY_H */
