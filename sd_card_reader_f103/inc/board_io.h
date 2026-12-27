#ifndef BOARD_IO_H
#define BOARD_IO_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    BTN_EVENT_NONE   = 0,
    BTN_EVENT_NEXT   = 1, /* PA0: Вниз в меню / Следующая строка */
    BTN_EVENT_SELECT = 2  /* PA9: Открыть файл / Вернуться в меню */
} btn_event_t;

void board_io_init(void);
void led_blink(uint8_t count, uint32_t delay_ms);

/* Ожидание нажатия с антидребезгом (возвращает проверенное событие) */
btn_event_t board_wait_button(void);
void board_clear_events(void);

#endif /* BOARD_IO_H */
