#ifndef UART_IO_H
#define UART_IO_H

void uart_init(void);
void uart_puts(const char *s);
void uart_new_line(void);

#endif