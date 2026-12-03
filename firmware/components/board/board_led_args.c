#include "board_led_args.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

bool board_led_parse(int argc, char **argv, board_led_cmd_t *out)
{
    if (argc < 2 || argc > 3 || argv == NULL || out == NULL) {
        return false;
    }
    const char *sub = argv[1];
    if (strcmp(sub, "on") == 0 || strcmp(sub, "off") == 0) {
        if (argc != 2) {
            return false;
        }
        out->mode = (sub[1] == 'n') ? BOARD_LED_MODE_ON : BOARD_LED_MODE_OFF;
        out->period_ms = 0;
        return true;
    }
    if (strcmp(sub, "blink") == 0) {
        uint32_t period = BOARD_LED_BLINK_DEFAULT_MS;
        if (argc == 3) {
            const char *s = argv[2];
            char *end = NULL;
            if (s[0] < '0' || s[0] > '9') {   /* niente segno, spazi o stringa vuota */
                return false;
            }
            errno = 0;
            unsigned long v = strtoul(s, &end, 10);
            if (errno != 0 || *end != '\0' || v < BOARD_LED_BLINK_MIN_MS || v > BOARD_LED_BLINK_MAX_MS) {
                return false;
            }
            period = (uint32_t)v;
        }
        out->mode = BOARD_LED_MODE_BLINK;
        out->period_ms = period;
        return true;
    }
    return false;
}

const char *board_led_mode_name(board_led_mode_t mode)
{
    switch (mode) {
    case BOARD_LED_MODE_ON:    return "on";
    case BOARD_LED_MODE_OFF:   return "off";
    case BOARD_LED_MODE_BLINK: return "blink";
    }
    return "unknown";
}
