#ifndef SD_SPI_H
#define SD_SPI_H

#include <stdint.h>

void sd_spi_init(void);
uint8_t sd_init(void);
uint8_t sd_read_block(uint8_t *buff, uint32_t sector);
uint8_t sd_write_block(const uint8_t *buff, uint32_t sector);
uint8_t spi1_rw(uint8_t out);


#endif