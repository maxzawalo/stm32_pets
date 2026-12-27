#include "file_menu.h"
#include "ili9341.h"
#include "ff.h"

#include <stdio.h>
#include <string.h>

const char* const MENU_HINT_MENU = "NEXT:Next    MENU:Menu";
const char* const MENU_HINT_SELECT = "NEXT:Next    MENU:Select";
const char* const MENU_HINT_RESTART = "NEXT:Restart  MENU:Menu";

uint8_t scan_sd_files(char files[MAX_FILES][13])
{
    DIR dir;
    FILINFO fno;
    uint8_t count = 0;

    if (f_opendir(&dir, "/") == FR_OK) {
        while (f_readdir(&dir, &fno) == FR_OK && fno.fname[0] != 0) {
            if (!(fno.fattrib & AM_DIR) && !(fno.fattrib & AM_HID) && !(fno.fattrib & AM_SYS)) {
                strncpy(files[count], fno.fname, 12);
                files[count][12] = '\0';
                count++;
                if (count >= MAX_FILES) break;
            }
        }
        f_closedir(&dir);
    }
    return count;
}

void draw_file_menu(char files[MAX_FILES][13], uint8_t count, uint8_t selected)
{
    char header[32];
    char item_buf[24];

    tft_fill_rect(0, 0, TFT_WIDTH, 28, COLOR_DARKBLUE);
    snprintf(header, sizeof(header), "SELECT FILE (%u)", count);
    tft_draw_string(8, 6, header, COLOR_YELLOW, COLOR_DARKBLUE, 2);

    tft_fill_rect(0, 30, TFT_WIDTH, TFT_HEIGHT - 30, COLOR_BLACK);

    uint8_t visible = (count > 8) ? 8 : count;
    for (uint8_t i = 0; i < visible; i++) {
        uint16_t y = 36 + i * 20;
        if (i == selected) {
            snprintf(item_buf, sizeof(item_buf), "> %-12s", files[i]);
            tft_draw_string(8, y, item_buf, COLOR_YELLOW, COLOR_BLACK, 2);
        } else {
            snprintf(item_buf, sizeof(item_buf), "- %-12s", files[i]);
            tft_draw_string(8, y, item_buf, COLOR_WHITE, COLOR_BLACK, 2);
        }
    }

    tft_draw_string(8, 214, MENU_HINT_SELECT, COLOR_CYAN, COLOR_BLACK, 2);
}



void update_menu_cursor(char files[MAX_FILES][13], uint8_t old_sel, uint8_t new_sel)
{
    char item_buf[24];

    if (old_sel < 8) {
        snprintf(item_buf, sizeof(item_buf), "- %-12s", files[old_sel]);
        tft_draw_string(8, 36 + old_sel * 20, item_buf, COLOR_WHITE, COLOR_BLACK, 2);
    }
    if (new_sel < 8) {
        snprintf(item_buf, sizeof(item_buf), "> %-12s", files[new_sel]);
        tft_draw_string(8, 36 + new_sel * 20, item_buf, COLOR_YELLOW, COLOR_BLACK, 2);
    }
}