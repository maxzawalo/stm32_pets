#include "ili9341.h"
#include "font5x7.h"
#include "sd_spi.h"

#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <FreeRTOS.h>
#include <task.h>
#include <stdbool.h>

#define SD_CS_PORT GPIOA
#define SD_CS_PIN GPIO4

/* Декодер следующего символа из строки (поддерживает и UTF-8, и Windows-1251) */
static uint8_t next_cp1251_char(const char **p)
{
    const uint8_t *s = (const uint8_t *)(*p);
    uint8_t b0 = s[0];

    if (b0 == 0xD0 && s[1] != 0)
    {
        uint8_t b1 = s[1];
        if (b1 == 0x81)
        {
            *p += 2;
            return 168;
        } /* Ё */
        if (b1 >= 0x90 && b1 <= 0xBF)
        {
            *p += 2;
            return b1 + 48; /* А..Я, а..п */
        }
    }
    else if (b0 == 0xD1 && s[1] != 0)
    {
        uint8_t b1 = s[1];
        if (b1 == 0x91)
        {
            *p += 2;
            return 184;
        } /* ё */
        if (b1 >= 0x80 && b1 <= 0x8F)
        {
            *p += 2;
            return b1 + 112; /* р..я */
        }
    }

    *p += 1;
    return b0;
}

/* ==================== НИЗКОУРОВНЕВЫЙ ОБМЕН ПО SPI1 ==================== */
static void tft_cmd(uint8_t cmd)
{
    gpio_set(SD_CS_PORT, SD_CS_PIN);
    gpio_clear(TFT_PORT, TFT_DC_PIN);
    gpio_clear(TFT_PORT, TFT_CS_PIN);
    spi1_rw(cmd);
    gpio_set(TFT_PORT, TFT_CS_PIN);
}

static void tft_data(uint8_t data)
{
    gpio_set(SD_CS_PORT, SD_CS_PIN);
    gpio_set(TFT_PORT, TFT_DC_PIN);
    gpio_clear(TFT_PORT, TFT_CS_PIN);
    spi1_rw(data);
    gpio_set(TFT_PORT, TFT_CS_PIN);
}

static void tft_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    tft_cmd(0x2A);
    tft_data(x0 >> 8);
    tft_data(x0 & 0xFF);
    tft_data(x1 >> 8);
    tft_data(x1 & 0xFF);

    tft_cmd(0x2B);
    tft_data(y0 >> 8);
    tft_data(y0 & 0xFF);
    tft_data(y1 >> 8);
    tft_data(y1 & 0xFF);

    tft_cmd(0x2C);
}

/* ==================== ФУНКЦИИ ОТРИСОВКИ ==================== */
void tft_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (x >= TFT_WIDTH || y >= TFT_HEIGHT)
        return;
    if (x + w > TFT_WIDTH)
        w = TFT_WIDTH - x;
    if (y + h > TFT_HEIGHT)
        h = TFT_HEIGHT - y;

    tft_set_window(x, y, x + w - 1, y + h - 1);

    gpio_set(SD_CS_PORT, SD_CS_PIN);
    gpio_set(TFT_PORT, TFT_DC_PIN);
    gpio_clear(TFT_PORT, TFT_CS_PIN);

    uint32_t total = (uint32_t)w * h;

    /* Быстрая заливка для чёрного (0x0000) и белого (0xFFFF) с безопасным таймингом NOP для Proteus */
    if (color == 0x0000 || color == 0xFFFF)
    {
        if (color == 0xFFFF)
            GPIOA_BSRR = GPIO7; /* MOSI = 1 */
        else
            GPIOA_BRR = GPIO7; /* MOSI = 0 */

        for (uint32_t i = 0; i < total * 16; i++)
        {
            GPIOA_BSRR = GPIO5; /* SCK = 1 */
            __asm__("nop");
            GPIOA_BRR = GPIO5; /* SCK = 0 */
            __asm__("nop");
        }
    }
    else
    {
        uint8_t hi = color >> 8;
        uint8_t lo = color & 0xFF;
        for (uint32_t i = 0; i < total; i++)
        {
            for (uint8_t b = 0x80; b; b >>= 1)
            {
                if (hi & b)
                    GPIOA_BSRR = GPIO7;
                else
                    GPIOA_BRR = GPIO7;
                GPIOA_BSRR = GPIO5;
                __asm__("nop");
                GPIOA_BRR = GPIO5;
            }
            for (uint8_t b = 0x80; b; b >>= 1)
            {
                if (lo & b)
                    GPIOA_BSRR = GPIO7;
                else
                    GPIOA_BRR = GPIO7;
                GPIOA_BSRR = GPIO5;
                __asm__("nop");
                GPIOA_BRR = GPIO5;
            }
        }
    }

    gpio_set(TFT_PORT, TFT_CS_PIN);
}

void tft_draw_char(uint16_t x, uint16_t y, uint8_t c, uint16_t fg, uint16_t bg, uint8_t scale)
{
    const uint8_t *glyph = font5x7_get_glyph(c);

    uint16_t w = 6 * scale;
    uint16_t h = 8 * scale;

    tft_set_window(x, y, x + w - 1, y + h - 1);

    gpio_set(SD_CS_PORT, SD_CS_PIN);
    gpio_set(TFT_PORT, TFT_DC_PIN);
    gpio_clear(TFT_PORT, TFT_CS_PIN);

    uint8_t fg_hi = fg >> 8, fg_lo = fg & 0xFF;
    uint8_t bg_hi = bg >> 8, bg_lo = bg & 0xFF;

    for (uint8_t row = 0; row < 8; row++)
    {
        for (uint8_t sy = 0; sy < scale; sy++)
        {
            for (uint8_t col = 0; col < 6; col++)
            {
                bool is_fg = (col < 5) && (glyph[col] & (1 << row));
                uint8_t hi = is_fg ? fg_hi : bg_hi;
                uint8_t lo = is_fg ? fg_lo : bg_lo;

                for (uint8_t sx = 0; sx < scale; sx++)
                {
                    spi1_rw(hi);
                    spi1_rw(lo);
                }
            }
        }
    }

    gpio_set(TFT_PORT, TFT_CS_PIN);
}

uint16_t tft_draw_string(uint16_t x, uint16_t y, const char *str, uint16_t fg, uint16_t bg, uint8_t scale)
{
    uint16_t cur_x = x;
    uint16_t cur_y = y;
    uint16_t char_w = 6 * scale;
    uint16_t line_h = 8 * scale + 2;
    uint16_t max_x = TFT_WIDTH - 4;

    while (*str)
    {
        if (*str == '\r')
        {
            str++;
            continue;
        }

        if (*str == '\n')
        {
            cur_x = x;
            cur_y += line_h;
            str++;
            continue;
        }

        /* Убираем пробелы в самом начале строки */
        if (cur_x == x && *str == ' ')
        {
            while (*str == ' ')
                str++;
            continue;
        }

        /* Отрисовка пробела в середине строки */
        if (*str == ' ')
        {
            if (cur_x + char_w > max_x)
            {
                cur_x = x;
                cur_y += line_h;
                while (*str == ' ')
                    str++;
            }
            else
            {
                if (cur_y + 8 * scale > TFT_HEIGHT)
                    break;
                tft_draw_char(cur_x, cur_y, ' ', fg, bg, scale);
                cur_x += char_w;
                str++;
            }
            continue;
        }

        /* Считаем количество видимых символов (глифов) в слове с учётом UTF-8 */
        const char *scan = str;
        uint16_t word_glyphs = 0;
        while (*scan && *scan != ' ' && *scan != '\r' && *scan != '\n')
        {
            next_cp1251_char(&scan);
            word_glyphs++;
        }
        const char *word_end = scan;
        uint16_t word_px = word_glyphs * char_w;

        /* Если слово не влезает в остаток строки, но влезает в целую строку — переносим */
        if (cur_x > x && (cur_x + word_px > max_x) && (x + word_px <= max_x))
        {
            cur_x = x;
            cur_y += line_h;
        }

        /* Рисуем слово посимвольно */
        while (str < word_end)
        {
            uint8_t ch = next_cp1251_char(&str);
            if (cur_x + char_w > max_x)
            {
                cur_x = x;
                cur_y += line_h;
            }
            if (cur_y + 8 * scale > TFT_HEIGHT)
            {
                return cur_y + line_h + 2;
            }
            tft_draw_char(cur_x, cur_y, ch, fg, bg, scale);
            cur_x += char_w;
        }
    }

    return cur_y + line_h + 2;
}

/* ==================== ИНИЦИАЛИЗАЦИЯ ILI9341 ==================== */
void tft_init(void)
{
    rcc_periph_clock_enable(TFT_RCC);

    gpio_set_mode(TFT_PORT, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_PUSHPULL,
                  TFT_CS_PIN | TFT_DC_PIN | TFT_RST_PIN);
    gpio_set(TFT_PORT, TFT_CS_PIN | TFT_RST_PIN);

    gpio_clear(TFT_PORT, TFT_RST_PIN);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set(TFT_PORT, TFT_RST_PIN);
    vTaskDelay(pdMS_TO_TICKS(50));

    tft_cmd(0x01); /* Software Reset */
    vTaskDelay(pdMS_TO_TICKS(50));

    tft_cmd(0x3A); /* Pixel Format Set: 16-bit RGB565 */
    tft_data(0x55);

    tft_cmd(0x36); /* Memory Access Control: альбомная ориентация (320x240) */
    tft_data(0x28);

    tft_cmd(0x11); /* Sleep Out */
    vTaskDelay(pdMS_TO_TICKS(120));

    tft_cmd(0x29); /* Display ON */

    /* Заливка фона и стартовой шапки */
    tft_fill_rect(0, 0, TFT_WIDTH, TFT_HEIGHT, COLOR_BLACK);
    tft_fill_rect(0, 0, TFT_WIDTH, 28, COLOR_DARKBLUE);
    // tft_draw_string(8, 6, "File: data.txt", COLOR_YELLOW, COLOR_DARKBLUE, 2);
}
