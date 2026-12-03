#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "board_pins.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Configura il GPIO del LED e lo spegne. */
esp_err_t board_led_init(void);

/* Accende (true) o spegne (false) il LED di stato. */
void board_led_set(bool on);

/* Configura GPIO0 (pulsante BOOT) come ingresso con pull-up interno. Da chiamare all'avvio, con o senza CLI. */
esp_err_t board_button_init(void);

/* Legge il pulsante BOOT (GPIO0, attivo basso): true se premuto. */
bool board_button_pressed(void);

/* Registra i comandi `led` e `button` nella CLI (dopo cli_start()). Lo stato iniziale del LED e' blink 500 ms. */
esp_err_t board_cli_register(void);

#ifdef __cplusplus
}
#endif
