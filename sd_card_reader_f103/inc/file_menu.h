#ifndef FILE_MENU_H
#define FILE_MENU_H

#include <stdint.h>

#define MAX_FILES 10

extern const char* const MENU_HINT_MENU;
extern const char* const MENU_HINT_SELECT;
extern const char* const MENU_HINT_RESTART;

uint8_t scan_sd_files(char files[MAX_FILES][13]);
void draw_file_menu(char files[MAX_FILES][13], uint8_t count, uint8_t selected);
void update_menu_cursor(char files[MAX_FILES][13], uint8_t old_sel, uint8_t new_sel);

#endif /* FILE_MENU_H */