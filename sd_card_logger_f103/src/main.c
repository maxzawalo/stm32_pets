#include "adc_dma.h"
#include "uart_io.h"
#include "sd_spi.h"
#include "ds1307.h"
#include "ff.h"

#include <libopencm3/stm32/rcc.h>
#include <FreeRTOS.h>
#include <task.h>
#include <stdio.h>

extern void i2c1_init(void);

static void task_datalogger(void *pvParameters)
{
    (void)pvParameters;
    FATFS fs;
    FIL file;
    FRESULT res;
    rtc_time_t now = {0};
    char filename[16];
    char log_line[128];
    UINT bw;

    vTaskDelay(pdMS_TO_TICKS(100));

    res = f_mount(&fs, "", 1);
    if (res != FR_OK) {
        snprintf(log_line, sizeof(log_line), "ERR: SD mount failed, code=%d\r\n", res);
        uart_puts(log_line);
        while (1) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
    uart_puts("SD MOUNTED OK\r\n");

    while (1) {
        if (ds1307_get_time(&now) != 0) {
            uart_puts("ERR: DS1307 NACK\r\n");
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        adc_read_all();

        snprintf(filename, sizeof(filename), "20%02u%02u%02u.CSV",
                 now.year, now.month, now.date);

        int len = snprintf(log_line, sizeof(log_line),
                           "%02u:%02u:%02u; %u; %u; %u; %u\r\n",
                           now.hour, now.min, now.sec,
                           adc_buf[0], adc_buf[1], adc_buf[2], adc_buf[3]);

        uart_puts(log_line);

        res = f_open(&file, filename, FA_OPEN_APPEND | FA_WRITE);
        if (res == FR_OK) {
            if (f_size(&file) == 0) {
                const char *header = "Time;ADC0(PA0);ADC1(PA1);ADC3(PA3);ADC8(PB0)\r\n";
                f_write(&file, header, 46, &bw);
            }
            f_write(&file, log_line, (UINT)len, &bw);
            f_close(&file);
        } else {
            snprintf(log_line, sizeof(log_line), "ERR: File write (%s) code=%d\r\n", filename, res);
            uart_puts(log_line);
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

int main(void)
{
    rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);

    uart_init();
    uart_puts("UART OK\r\n");

    adc_dma_init();
    i2c1_init();
    ds1307_init();
    sd_spi_init();

    uart_puts("DATALOGGER BOOT OK\r\n");

    xTaskCreate(task_datalogger, "LOGGER", 1024, NULL, tskIDLE_PRIORITY + 1, NULL);

    vTaskStartScheduler();

    while (1) {}
    return 0;
}
