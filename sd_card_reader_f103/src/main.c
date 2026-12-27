#include "uart_io.h"
#include "sd_spi.h"
#include "ff.h"
#include "ili9341.h"
#include "board_io.h"
#include "text_utils.h"
#include "file_menu.h"

#include <libopencm3/stm32/rcc.h>
#include <FreeRTOS.h>
#include <task.h>

#include <stdio.h>
#include <stdbool.h>

static void task_sd_reader(void *pvParameters)
{
    (void)pvParameters;
    FATFS fs;
    FIL file;
    FRESULT res;

    char files[MAX_FILES][13];
    uint8_t file_count = 0;
    uint8_t selected_idx = 0;
    bool in_menu = true;

    char line_buf[160];
    char info_buf[64];
    uint32_t line_num = 0;
    uint16_t cursor_y = 36;
    uint16_t max_used_y = 36;

    vTaskDelay(pdMS_TO_TICKS(100));

    uart_puts("1. Mounting SD...\r\n");
    res = f_mount(&fs, "", 1);
    if (res != FR_OK) {
        snprintf(info_buf, sizeof(info_buf), "ERR: SD mount (%d)\r\n", res);
        uart_puts(info_buf);
        tft_init();
        tft_draw_string(8, 40, info_buf, COLOR_RED, COLOR_BLACK, 2);
        while (1) {
            led_blink(1, 200);
            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }

    uart_puts("2. Scanning files...\r\n");
    file_count = scan_sd_files(files);

    uart_puts("3. Init TFT...\r\n");
    tft_init();

    if (file_count == 0) {
        uart_puts("ERR: No files found on SD!\r\n");
        tft_fill_rect(0, 30, TFT_WIDTH, 40, COLOR_BLACK);
        tft_draw_string(8, 40, "ERR: SD card empty!", COLOR_RED, COLOR_BLACK, 2);
        while (1) {
            led_blink(1, 200);
            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }

    uart_puts("Found files:\r\n");
    for (uint8_t i = 0; i < file_count; i++) {
        snprintf(info_buf, sizeof(info_buf), "  [%u] %s\r\n", i + 1, files[i]);
        uart_puts(info_buf);
    }

    led_blink(2, 100);
    draw_file_menu(files, file_count, selected_idx);
    uart_puts("READY. ");
    uart_puts(MENU_HINT_SELECT);
    uart_new_line();

    board_clear_events();

    while (1) {
        btn_event_t ev = board_wait_button();
        if (ev == BTN_EVENT_NONE) {
            continue;
        }

        if (in_menu) {
            /* ==================== РЕЖИМ МЕНЮ ВЫБОРА ФАЙЛА ==================== */
            if (ev == BTN_EVENT_NEXT) {
                uint8_t old_idx = selected_idx;
                selected_idx = (selected_idx + 1) % file_count;
                led_blink(1, 40);
                update_menu_cursor(files, old_idx, selected_idx);
            } else if (ev == BTN_EVENT_SELECT) {
                res = f_open(&file, files[selected_idx], FA_READ);
                if (res == FR_OK) {
                    in_menu = false;
                    line_num = 0;
                    cursor_y = 36;
                    max_used_y = 36;
                    led_blink(2, 60);

                    tft_fill_rect(0, 0, TFT_WIDTH, 28, COLOR_DARKBLUE);
                    snprintf(info_buf, sizeof(info_buf), "File: %s", files[selected_idx]);
                    tft_draw_string(8, 6, info_buf, COLOR_YELLOW, COLOR_DARKBLUE, 2);

                    tft_fill_rect(0, 30, TFT_WIDTH, TFT_HEIGHT - 30, COLOR_BLACK);
                    max_used_y = tft_draw_string(8, cursor_y, MENU_HINT_MENU, COLOR_GREEN, COLOR_BLACK, 2);

                    snprintf(info_buf, sizeof(info_buf), "\r\n=== OPENED: %s ===\r\n", files[selected_idx]);
                    uart_puts(info_buf);
                    uart_puts(MENU_HINT_MENU);
                    uart_new_line();
                } else {
                    snprintf(info_buf, sizeof(info_buf), "ERR: Open %s (%d)\r\n", files[selected_idx], res);
                    uart_puts(info_buf);
                }
            }
        } else {
            /* ==================== РЕЖИМ ЧТЕНИЯ ОТКРЫТОГО ФАЙЛА ==================== */
            if (ev == BTN_EVENT_SELECT) {
                f_close(&file);
                in_menu = true;
                led_blink(2, 60);
                draw_file_menu(files, file_count, selected_idx);
                uart_puts("\r\n=== BACK TO MENU ===\r\n");
            } else if (ev == BTN_EVENT_NEXT) {
                if (line_num == 0 || cursor_y > (TFT_HEIGHT - 40)) {
                    uint16_t clear_h = (max_used_y > 30) ? (max_used_y - 30) : (TFT_HEIGHT - 30);
                    if (clear_h > TFT_HEIGHT - 30) clear_h = TFT_HEIGHT - 30;
                    tft_fill_rect(0, 30, TFT_WIDTH, clear_h, COLOR_BLACK);
                    cursor_y = 36;
                    max_used_y = 36;
                }

                if (f_gets(line_buf, sizeof(line_buf), &file) != NULL) {
                    strip_newline(line_buf);
                    line_num++;
                    led_blink(1, 50);

                    snprintf(info_buf, sizeof(info_buf), "Line:%-4lu", (unsigned long)line_num);
                    tft_draw_string(205, 6, info_buf, COLOR_CYAN, COLOR_DARKBLUE, 2);

                    cursor_y = tft_draw_string(8, cursor_y, line_buf, COLOR_WHITE, COLOR_BLACK, 2);
                    if (cursor_y > max_used_y) {
                        max_used_y = cursor_y;
                    }

                    uart_puts_translit(line_buf);
                    uart_new_line();
                } else {
                    led_blink(2, 100);
                    uint16_t clear_h = (max_used_y > 30) ? (max_used_y - 30) : (TFT_HEIGHT - 30);
                    if (clear_h > TFT_HEIGHT - 30) clear_h = TFT_HEIGHT - 30;
                    tft_fill_rect(0, 30, TFT_WIDTH, clear_h, COLOR_BLACK);

                    tft_draw_string(8, 40, "=== END OF FILE ===", COLOR_YELLOW, COLOR_BLACK, 2);
                    max_used_y = tft_draw_string(8, 70, MENU_HINT_RESTART, COLOR_GREEN, COLOR_BLACK, 2);

                    uart_puts("\r\n=== END OF FILE ===\r\n");
                    uart_puts(MENU_HINT_RESTART);
                    uart_new_line();

                    f_lseek(&file, 0);
                    line_num = 0;
                    cursor_y = 36;
                }
            }
        }

        board_clear_events();
    }
}

int main(void)
{
    rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);

    board_io_init();
    sd_spi_init();
    uart_init();

    uart_puts("SYSTEM BOOT OK\r\n");

    if (xTaskCreate(task_sd_reader, "SD_READ", 1024, NULL, tskIDLE_PRIORITY + 1, NULL) != pdPASS) {
        uart_puts("ERR: FreeRTOS Heap full!\r\n");
    }

    vTaskStartScheduler();

    while (1) {}
    return 0;
}