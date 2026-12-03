---
titolo: USB nativa e download mode
tag: [hardware, usb, flash]
fonti: [https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf, https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h, https://raw.githubusercontent.com/platformio/platform-espressif32/develop/boards/lolin_s2_mini.json, https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/cdc_dfu_flash.html, https://circuitpython.org/board/lolin_s2_mini/]
aggiornato: 2026-12-03
stato: bozza
---

# USB nativa e download mode

## USB nativa

- Nessun convertitore USB-UART: D+/D− sono sui GPIO20/GPIO19 [S].
- VID:PID con firmware Arduino: `303A:80C2` [V][P].
- Sul PC di sviluppo la board appare come COM56 (osservato il 2026-12-03).
- Il board json PlatformIO ha già USB CDC on boot attivo [P].

> **Delta S2 mini:** la specifica non cita la USB nativa; sull'S2 mini è l'unica porta seriale e il
> numero COM cambia fra firmware e download mode. Vedi
> [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Upload con PlatformIO

Upload a 921600 baud con "1200 bps touch" per entrare in download mode [P].

## Download mode manuale

1. Tenere premuto BOOT (GPIO0).
2. Premere e rilasciare RESET.
3. Rilasciare BOOT.

[U][C]. In download mode la board si presenta come un altro dispositivo USB, quindi la porta COM cambia
(PID della ROM e numero COM: da confermare).

## Fonti

- [S] https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf
- [V] https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h
- [P] https://raw.githubusercontent.com/platformio/platform-espressif32/develop/boards/lolin_s2_mini.json
- [U] https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/cdc_dfu_flash.html
- [C] https://circuitpython.org/board/lolin_s2_mini/

## Vedi anche

- [Wemos S2 mini](wemos-s2-mini.md)
- [Pinout](pinout.md)
- [Stack tecnologico](../firmware/stack-tecnologico.md)
