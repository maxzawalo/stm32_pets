#ifndef FONT5X7_H
#define FONT5X7_H

#include <stdint.h>

/* Возвращает указатель на 5 байт глифа для символа в кодировке CP1251/ASCII */
const uint8_t *font5x7_get_glyph(uint8_t c);

#endif /* FONT5X7_H */