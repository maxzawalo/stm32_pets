#include "text_utils.h"
#include "uart_io.h"

#include <stdint.h>
#include <string.h>

void strip_newline(char *s)
{
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n')) {
        s[--len] = '\0';
    }
}

void uart_puts_translit(const char *str)
{
    static const char * const map_upper[32] = {
        "A","B","V","G","D","E","Zh","Z","I","Y","K","L","M","N","O","P",
        "R","S","T","U","F","Kh","Ts","Ch","Sh","Shch","","Y","","E","Yu","Ya"
    };
    static const char * const map_lower[32] = {
        "a","b","v","g","d","e","zh","z","i","y","k","l","m","n","o","p",
        "r","s","t","u","f","kh","ts","ch","sh","shch","","y","","e","yu","ya"
    };

    const uint8_t *s = (const uint8_t *)str;
    char out[2] = {0, 0};

    while (*s) {
        if (s[0] == 0xD0 && s[1] != 0) {
            if (s[1] == 0x81) { uart_puts("Yo"); s += 2; continue; }
            if (s[1] >= 0x90 && s[1] <= 0xAF) {
                uart_puts(map_upper[s[1] - 0x90]);
                s += 2;
                continue;
            }
            if (s[1] >= 0xB0 && s[1] <= 0xBF) {
                uart_puts(map_lower[s[1] - 0xB0]);
                s += 2;
                continue;
            }
        } else if (s[0] == 0xD1 && s[1] != 0) {
            if (s[1] == 0x91) { uart_puts("yo"); s += 2; continue; }
            if (s[1] >= 0x80 && s[1] <= 0x8F) {
                uart_puts(map_lower[s[1] - 0x80 + 16]);
                s += 2;
                continue;
            }
        }

        out[0] = (char)(*s);
        uart_puts(out);
        s++;
    }
}