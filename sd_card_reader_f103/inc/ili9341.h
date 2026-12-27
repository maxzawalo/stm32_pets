#ifndef ILI9341_H
#define ILI9341_H

#include <stdint.h>

/* Пины управления ILI9341 на порту GPIOA (SCK=PA5 и MOSI=PA7 общие с SD-картой) */
#define TFT_RCC        RCC_GPIOA
#define TFT_PORT       GPIOA
#define TFT_CS_PIN     GPIO3   /* Вывод 13 (PA3) */
#define TFT_DC_PIN     GPIO8   /* Вывод 29 (PA8) */
#define TFT_RST_PIN    GPIO1   /* Вывод 11 (PA1) */

/* Размеры в альбомной ориентации */
#define TFT_WIDTH      320
#define TFT_HEIGHT     240

/* Основные цвета RGB565 */
#define COLOR_BLACK    0x0000
#define COLOR_WHITE    0xFFFF
#define COLOR_GREEN    0x07E0
#define COLOR_CYAN     0x07FF
#define COLOR_YELLOW   0xFFE0
#define COLOR_RED      0xF800
#define COLOR_DARKBLUE 0x0010

void tft_init(void);
void tft_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void tft_draw_char(uint16_t x, uint16_t y, uint8_t c, uint16_t fg, uint16_t bg, uint8_t scale);
uint16_t tft_draw_string(uint16_t x, uint16_t y, const char *str, uint16_t fg, uint16_t bg, uint8_t scale);

#endif /* ILI9341_H */