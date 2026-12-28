#ifndef MODBUS_ALS_H
#define MODBUS_ALS_H

#include <stdint.h>
#include <stdbool.h>

#define MODBUS_MAX_SENSORS  10U

void modbus_init(void);

/* Чтение датчика освещенности (Ambient Light Sensor): возвращает миллилюксы (lux * 1000) */
bool modbus_read_lux_mlux(uint8_t slave_addr, uint32_t *out_mlux);

/* Чтение датчика температуры и влажности (RS-WS-N01-8-T): возвращает значения * 10 */
bool modbus_read_th_x10(uint8_t slave_addr, int16_t *out_temp_x10, uint16_t *out_hum_x10);

#endif
