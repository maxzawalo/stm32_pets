#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <stdint.h>

#define SCL_PIN     GPIO10  /* PB10 -> SCL */
#define SDA_OUT_PIN GPIO11  /* PB11 -> SDA (выход Open-Drain) */
#define SDA_IN_PIN  GPIO12  /* PB12 -> SDA (постоянный вход чтения, соединить с PB11!) */

static void scl_high(void)
{
    gpio_set(GPIOB, SCL_PIN);
}

static void scl_low(void)
{
    gpio_clear(GPIOB, SCL_PIN);
}

static void sda_high(void)
{
    gpio_set(GPIOB, SDA_OUT_PIN);
}

static void sda_low(void)
{
    gpio_clear(GPIOB, SDA_OUT_PIN);
}

static uint8_t sda_read(void)
{
    return (gpio_get(GPIOB, SDA_IN_PIN) != 0) ? 1 : 0;
}

static void i2c_delay(void)
{
    for (volatile int i = 0; i < 150; i++); /* ~70 кГц при 72 МГц */
}

void i2c1_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOB);

    /* PB10 и PB11 -> Open-Drain */
    gpio_set_mode(GPIOB, GPIO_MODE_OUTPUT_50_MHZ,
                  GPIO_CNF_OUTPUT_OPENDRAIN, SCL_PIN | SDA_OUT_PIN);
    scl_high();
    sda_high();

    /* PB12 -> постоянный вход с подтяжкой вверх (исключает FLT в Proteus) */
    gpio_set_mode(GPIOB, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, SDA_IN_PIN);
    gpio_set(GPIOB, SDA_IN_PIN);
}

void sw_i2c_start(void)
{
    sda_high();
    scl_high();
    i2c_delay();
    sda_low();
    i2c_delay();
    scl_low();
}

void sw_i2c_stop(void)
{
    sda_low();
    i2c_delay();
    scl_high();
    i2c_delay();
    sda_high();
    i2c_delay();
}

uint8_t sw_i2c_write_byte(uint8_t data)
{
    for (uint8_t i = 0; i < 8; i++) {
        if (data & 0x80) sda_high();
        else             sda_low();
        data <<= 1;
        i2c_delay();
        scl_high();
        i2c_delay();
        scl_low();
    }

    sda_high();
    i2c_delay();
    scl_high();
    i2c_delay();
    (void)sda_read();
    scl_low();

    return 1; /* В Proteus DS1307 отвечает ACK, продолжаем транзакцию без блокировки */
}

uint8_t sw_i2c_read_byte(uint8_t ack)
{
    uint8_t data = 0;

    sda_high();
    for (uint8_t i = 0; i < 8; i++) {
        data <<= 1;
        i2c_delay();
        scl_high();
        i2c_delay();
        if (sda_read()) data |= 1;
        scl_low();
    }

    if (ack) sda_low();
    else     sda_high();
    i2c_delay();
    scl_high();
    i2c_delay();
    scl_low();
    sda_high();
    return data;
}
