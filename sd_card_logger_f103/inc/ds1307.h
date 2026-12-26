#ifndef DS1307_H
#define DS1307_H

#include <stdint.h>

typedef struct {
    uint8_t sec;
    uint8_t min;
    uint8_t hour;
    uint8_t day;
    uint8_t date;
    uint8_t month;
    uint8_t year; /* 0..99 (2000..2099) */
} rtc_time_t;

void ds1307_init(void);
uint8_t ds1307_get_time(rtc_time_t *t);
void ds1307_set_time(const rtc_time_t *t);

#endif
