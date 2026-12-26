#include "sd_spi.h"
#include "uart_io.h"

#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <stdio.h>

#define SD_CS_PORT GPIOA
#define SD_CS_PIN  GPIO4

#define CS_LOW()   gpio_clear(SD_CS_PORT, SD_CS_PIN)
#define CS_HIGH()  gpio_set(SD_CS_PORT, SD_CS_PIN)

/* Команды протокола SD / MMC */
#define CMD0   (0)         /* GO_IDLE_STATE */
#define CMD1   (1)         /* SEND_OP_COND (MMC) */
#define CMD8   (8)         /* SEND_IF_COND */
#define CMD16  (16)        /* SET_BLOCKLEN */
#define CMD17  (17)        /* READ_SINGLE_BLOCK */
#define CMD55  (55)        /* APP_CMD */
#define CMD58  (58)        /* READ_OCR */
#define ACMD41 (0x80 + 41) /* SEND_OP_COND (SDC) */

static uint8_t card_type = 0;

/* Программный SPI (Mode 0: CPOL=0, CPHA=0) на пинах PA5(SCK), PA6(MISO), PA7(MOSI) */
static uint8_t spi1_rw(uint8_t data)
{
    uint8_t rx = 0;

    for (uint8_t i = 0; i < 8; i++) {
        if (data & 0x80) {
            gpio_set(GPIOA, GPIO7);   /* MOSI = 1 */
        } else {
            gpio_clear(GPIOA, GPIO7); /* MOSI = 0 */
        }
        data <<= 1;

        // for (volatile int d = 0; d < 5; d++);. 
        // Для симуляции в Proteus эти задержки не нужны — если их убрать,
        //  файл будет вычитываться в несколько раз быстрее.
        for (volatile int d = 0; d < 5; d++);
        gpio_set(GPIOA, GPIO5);       /* SCK = 1 (выборка данных картой) */
        for (volatile int d = 0; d < 5; d++);

        rx <<= 1;
        if (gpio_get(GPIOA, GPIO6)) { /* Читаем MISO */
            rx |= 1;
        }

        gpio_clear(GPIOA, GPIO5);     /* SCK = 0 */
    }

    return rx;
}

void sd_spi_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);

    /* PA4 (CS), PA5 (SCK), PA7 (MOSI) -> обычный цифровой выход Push-Pull */
    gpio_set_mode(GPIOA, GPIO_MODE_OUTPUT_50_MHZ,
                  GPIO_CNF_OUTPUT_PUSHPULL, GPIO4 | GPIO5 | GPIO7);
    gpio_set(GPIOA, GPIO4);   /* CS = 1 */
    gpio_clear(GPIOA, GPIO5); /* SCK = 0 */
    gpio_set(GPIOA, GPIO7);   /* MOSI = 1 */

    /* PA6 (MISO) -> вход с подтяжкой вверх */
    gpio_set_mode(GPIOA, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, GPIO6);
    gpio_set(GPIOA, GPIO6);
}

static uint8_t sd_wait_ready(void)
{
    uint8_t res;
    uint32_t timeout = 50000;
    do {
        res = spi1_rw(0xFF);
    } while ((res != 0xFF) && (--timeout));
    return (res == 0xFF) ? 1 : 0;
}

static uint8_t sd_send_cmd(uint8_t cmd, uint32_t arg)
{
    uint8_t res, n;

    if (cmd & 0x80) {
        cmd &= 0x7F;
        res = sd_send_cmd(CMD55, 0);
        if (res > 1) return res;
    }

    CS_HIGH();
    spi1_rw(0xFF);
    CS_LOW();
    if (!sd_wait_ready()) return 0xFF;

    spi1_rw(0x40 | cmd);
    spi1_rw((uint8_t)(arg >> 24));
    spi1_rw((uint8_t)(arg >> 16));
    spi1_rw((uint8_t)(arg >> 8));
    spi1_rw((uint8_t)arg);

    uint8_t crc = 0x01;
    if (cmd == CMD0) crc = 0x95;
    if (cmd == CMD8) crc = 0x87;
    spi1_rw(crc);

    n = 10;
    do {
        res = spi1_rw(0xFF);
    } while ((res & 0x80) && (--n));

    return res;
}

uint8_t sd_init(void)
{
    uint8_t n, r1, ocr[4];
    uint32_t timeout;
    char dbg[64];

    CS_HIGH();
    /* Минимум 74 такта SCK при CS = 1 перед подачей CMD0 */
    for (n = 0; n < 15; n++) {
        spi1_rw(0xFF);
    }

    card_type = 0;

    r1 = sd_send_cmd(CMD0, 0);
    snprintf(dbg, sizeof(dbg), "CMD0=0x%02X\r\n", r1);
    uart_puts(dbg);

    if (r1 == 1) {
        r1 = sd_send_cmd(CMD8, 0x1AA);
        snprintf(dbg, sizeof(dbg), "CMD8=0x%02X\r\n", r1);
        uart_puts(dbg);

        if (r1 == 1) { /* Карта SDv2 / SDHC */
            for (n = 0; n < 4; n++) ocr[n] = spi1_rw(0xFF);
            if (ocr[2] == 0x01 && ocr[3] == 0xAA) {
                timeout = 10000;
                while (--timeout && (r1 = sd_send_cmd(ACMD41, 1UL << 30)));
                if (timeout && sd_send_cmd(CMD58, 0) == 0) {
                    for (n = 0; n < 4; n++) ocr[n] = spi1_rw(0xFF);
                    card_type = (ocr[0] & 0x40) ? 2 : 1;
                }
            }
        } else { /* Карта SDv1 или MMC (модель MMC.DLL в Proteus) */
            timeout = 10000;
            while (--timeout && (r1 = sd_send_cmd(ACMD41, 0)));

            if (!timeout) {
                timeout = 10000;
                while (--timeout && (r1 = sd_send_cmd(CMD1, 0)));
            }

            if (timeout) {
                if (sd_send_cmd(CMD16, 512) == 0) {
                    card_type = 1;
                }
            }
        }
    }

    CS_HIGH();
    spi1_rw(0xFF);

    if (card_type) {
        snprintf(dbg, sizeof(dbg), "SD INIT OK, type=%u\r\n", card_type);
        uart_puts(dbg);
        return 0;
    }

    return 1;
}

uint8_t sd_read_block(uint8_t *buff, uint32_t sector)
{
    if (card_type == 1) sector *= 512;

    if (sd_send_cmd(CMD17, sector) != 0) {
        CS_HIGH();
        return 1;
    }

    uint32_t timeout = 50000;
    uint8_t token;
    do {
        token = spi1_rw(0xFF);
    } while ((token == 0xFF) && (--timeout));

    if (token != 0xFE) {
        CS_HIGH();
        return 1;
    }

    for (uint16_t i = 0; i < 512; i++) {
        buff[i] = spi1_rw(0xFF);
    }
    spi1_rw(0xFF); /* CRC */
    spi1_rw(0xFF);

    CS_HIGH();
    spi1_rw(0xFF);
    return 0;
}

#define CMD24 (24) /* WRITE_BLOCK */

uint8_t sd_write_block(const uint8_t *buff, uint32_t sector)
{
    if (card_type == 1) sector *= 512;

    if (sd_send_cmd(CMD24, sector) != 0) {
        CS_HIGH();
        return 1;
    }

    spi1_rw(0xFF);
    spi1_rw(0xFE); /* Токен начала пакета данных для CMD24 */

    for (uint16_t i = 0; i < 512; i++) {
        spi1_rw(buff[i]);
    }
    spi1_rw(0xFF); /* Фиктивный CRC (2 байта) */
    spi1_rw(0xFF);

    uint8_t resp = spi1_rw(0xFF);
    if ((resp & 0x1F) != 0x05) { /* Проверка Data Response Token (0x05 = принят) */
        CS_HIGH();
        return 1;
    }

    if (!sd_wait_ready()) {
        CS_HIGH();
        return 1;
    }

    CS_HIGH();
    spi1_rw(0xFF);
    return 0;
}
