#include "uart_io.h"
#include "modbus_als.h"

#include <libopencm3/stm32/rcc.h>
#include <FreeRTOS.h>
#include <task.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>

/* ============================================================================
 * КОНФИГУРАЦИЯ ДАТЧИКОВ НА ШИНЕ RS-485 (до MODBUS_MAX_SENSORS = 10 каждого типа)
 * ============================================================================ */
static const uint8_t th_addrs[]  = { 11, 12, 13 };  /* Датчики температуры и влажности (RS-WS-N01-8-T) */
static const uint8_t als_addrs[] = { 1, 2 };        /* Датчики освещенности (Ambient Light Sensor) */

#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

#define TH_INTER_FRAME_MS   150U
#define ALS_INTER_FRAME_MS  50U
#define POLL_CYCLE_DELAY_MS 1000U

/* Форматирует текущее время работы системы (uptime) в строку "[ЧЧ:ММ:СС.ммм]" */
static void format_timestamp(char *buf, size_t len)
{
    uint32_t total_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    uint32_t ms       = total_ms % 1000U;
    uint32_t total_s  = total_ms / 1000U;
    uint32_t sec      = total_s % 60U;
    uint32_t min      = (total_s / 60U) % 60U;
    uint32_t hours    = total_s / 3600U;

    snprintf(buf, len, "[%02lu:%02lu:%02lu.%03lu]",
             (unsigned long)hours,
             (unsigned long)min,
             (unsigned long)sec,
             (unsigned long)ms);
}

static void poll_and_print_th(uint8_t addr)
{
    char ts[20];
    char msg[96];
    int16_t temp_x10 = 0;
    uint16_t hum_x10 = 0;

    bool ok = modbus_read_th_x10(addr, &temp_x10, &hum_x10);
    format_timestamp(ts, sizeof(ts));

    if (ok) {
        const char *sign = (temp_x10 < 0) ? "-" : "";
        int abs_t = abs((int)temp_x10);
        snprintf(msg, sizeof(msg), "%s Temp/Hum [%u]: %s%d.%d C, %u.%u %%\r\n",
                 ts, addr, sign, abs_t / 10, abs_t % 10, hum_x10 / 10, hum_x10 % 10);
    } else {
        snprintf(msg, sizeof(msg), "%s Temp/Hum [%u]: ERR (No response / CRC)\r\n", ts, addr);
    }
    uart_puts(msg);
}

static void poll_and_print_als(uint8_t addr)
{
    char ts[20];
    char msg[80];
    uint32_t mlux = 0;

    bool ok = modbus_read_lux_mlux(addr, &mlux);
    format_timestamp(ts, sizeof(ts));

    if (ok) {
        snprintf(msg, sizeof(msg), "%s Light    [%u]: %lu.%03lu lux\r\n",
                 ts, addr, (unsigned long)(mlux / 1000), (unsigned long)(mlux % 1000));
    } else {
        snprintf(msg, sizeof(msg), "%s Light    [%u]: ERR (No response / CRC)\r\n", ts, addr);
    }
    uart_puts(msg);
}

static void task_modbus_poll(void *pvParameters)
{
    (void)pvParameters;

    size_t th_count  = ARRAY_SIZE(th_addrs);
    size_t als_count = ARRAY_SIZE(als_addrs);

    if (th_count > MODBUS_MAX_SENSORS) {
        th_count = MODBUS_MAX_SENSORS;
    }
    if (als_count > MODBUS_MAX_SENSORS) {
        als_count = MODBUS_MAX_SENSORS;
    }

    vTaskDelay(pdMS_TO_TICKS(500));
    uart_puts("=== Modbus RS-485 Multi-Sensor Monitor ===\r\n");

    while (1) {
        for (size_t i = 0; i < th_count; i++) {
            poll_and_print_th(th_addrs[i]);
            vTaskDelay(pdMS_TO_TICKS(TH_INTER_FRAME_MS));
        }

        for (size_t i = 0; i < als_count; i++) {
            poll_and_print_als(als_addrs[i]);
            vTaskDelay(pdMS_TO_TICKS(ALS_INTER_FRAME_MS));
        }

        uart_puts("-------------------------------------------------------\r\n");
        vTaskDelay(pdMS_TO_TICKS(POLL_CYCLE_DELAY_MS));
    }
}

int main(void)
{
    rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);

    uart_init();
    modbus_init();

    uart_puts("SYSTEM BOOT OK\r\n");

    if (xTaskCreate(task_modbus_poll, "MB_POLL", 512, NULL, tskIDLE_PRIORITY + 1, NULL) != pdPASS) {
        uart_puts("ERR: FreeRTOS Heap full!\r\n");
    }

    vTaskStartScheduler();

    while (1) {}
    return 0;
}