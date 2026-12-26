#include "ds1307.h"

#define DS1307_ADDR 0x68

extern void sw_i2c_start(void);
extern void sw_i2c_stop(void);
extern uint8_t sw_i2c_write_byte(uint8_t data);
extern uint8_t sw_i2c_read_byte(uint8_t ack);

static uint8_t bcd2dec(uint8_t val) { return (uint8_t)(((val >> 4) * 10) + (val & 0x0F)); }
static uint8_t dec2bcd(uint8_t val) { return (uint8_t)(((val / 10) << 4) | (val % 10)); }

void ds1307_init(void)
{
    uint8_t sec_reg = 0;

    sw_i2c_start();
    if (!sw_i2c_write_byte((DS1307_ADDR << 1) | 0)) {
        sw_i2c_stop();
        return;
    }
    sw_i2c_write_byte(0x00);
    sw_i2c_stop();

    sw_i2c_start();
    if (!sw_i2c_write_byte((DS1307_ADDR << 1) | 1)) {
        sw_i2c_stop();
        return;
    }
    sec_reg = sw_i2c_read_byte(0);
    sw_i2c_stop();

    if (sec_reg & 0x80) {
        sw_i2c_start();
        sw_i2c_write_byte((DS1307_ADDR << 1) | 0);
        sw_i2c_write_byte(0x00);
        sw_i2c_write_byte(sec_reg & 0x7F);
        sw_i2c_stop();
    }
}

uint8_t ds1307_get_time(rtc_time_t *t)
{
    uint8_t raw[7];

    sw_i2c_start();
    if (!sw_i2c_write_byte((DS1307_ADDR << 1) | 0)) {
        sw_i2c_stop();
        return 1;
    }
    sw_i2c_write_byte(0x00);
    sw_i2c_stop();

    sw_i2c_start();
    if (!sw_i2c_write_byte((DS1307_ADDR << 1) | 1)) {
        sw_i2c_stop();
        return 1;
    }

    for (uint8_t i = 0; i < 7; i++) {
        raw[i] = sw_i2c_read_byte(i < 6 ? 1 : 0);
    }
    sw_i2c_stop();

    t->sec   = bcd2dec(raw[0] & 0x7F);
    t->min   = bcd2dec(raw[1] & 0x7F);
    t->hour  = bcd2dec(raw[2] & 0x3F);
    t->day   = bcd2dec(raw[3] & 0x07);
    t->date  = bcd2dec(raw[4] & 0x3F);
    t->month = bcd2dec(raw[5] & 0x1F);
    t->year  = bcd2dec(raw[6]);

    return 0;
}

void ds1307_set_time(const rtc_time_t *t)
{
    sw_i2c_start();
    if (!sw_i2c_write_byte((DS1307_ADDR << 1) | 0)) {
        sw_i2c_stop();
        return;
    }
    sw_i2c_write_byte(0x00);
    sw_i2c_write_byte(dec2bcd(t->sec) & 0x7F);
    sw_i2c_write_byte(dec2bcd(t->min));
    sw_i2c_write_byte(dec2bcd(t->hour) & 0x3F);
    sw_i2c_write_byte(dec2bcd(t->day));
    sw_i2c_write_byte(dec2bcd(t->date));
    sw_i2c_write_byte(dec2bcd(t->month));
    sw_i2c_write_byte(dec2bcd(t->year));
    sw_i2c_stop();
}
