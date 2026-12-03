/* Parsing degli argomenti del comando `led` (logica pura, testata sul PC). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_LED_BLINK_MIN_MS      50
#define BOARD_LED_BLINK_MAX_MS      5000
#define BOARD_LED_BLINK_DEFAULT_MS  500

typedef enum {
    BOARD_LED_MODE_OFF,
    BOARD_LED_MODE_ON,
    BOARD_LED_MODE_BLINK,
} board_led_mode_t;

typedef struct {
    board_led_mode_t mode;
    uint32_t period_ms;   /* solo per BOARD_LED_MODE_BLINK */
} board_led_cmd_t;

/* argv[0] = "led". Sintassi: on | off | blink [periodo_ms 50..5000]. true se valida. */
bool board_led_parse(int argc, char **argv, board_led_cmd_t *out);

/* Nome dello stato per la risposta `led=<stato>`: "on", "off", "blink". */
const char *board_led_mode_name(board_led_mode_t mode);

#ifdef __cplusplus
}
#endif
