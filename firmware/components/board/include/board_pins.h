#pragma once

/* Pin del progetto sulla Wemos S2 mini (vedi kb/hardware/pinout.md). */
#define BOARD_PIN_I2C_SDA     33
#define BOARD_PIN_I2C_SCL     35
#define BOARD_PIN_LED         15   /* LED on-board, attivo alto */
#define BOARD_PIN_BUTTON      0    /* pulsante BOOT, attivo basso; serve il pull-up interno (nessun pull-up efficace sulla S2 mini, T5) */

#define BOARD_LED_ACTIVE_LEVEL     1
#define BOARD_BUTTON_ACTIVE_LEVEL  0
