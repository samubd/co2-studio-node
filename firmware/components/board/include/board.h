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

#ifdef __cplusplus
}
#endif
