---
titolo: Wemos S2 mini — pinout
tag: [hardware, pinout, gpio]
fonti: [https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h, https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf, https://docs.espressif.com/projects/esptool/en/latest/esp32s2/advanced-topics/boot-mode-selection.html, https://circuitpython.org/board/lolin_s2_mini/, https://documentation.espressif.com/esp32-s2_datasheet_en.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# Wemos S2 mini — pinout

## Pin Arduino (variant `lolin_s2_mini`)

| Funzione | GPIO |
| :--- | :--- |
| SDA | 33 |
| SCL | 35 |
| TX | 39 |
| RX | 37 |
| SS | 12 |
| MOSI | 11 |
| MISO | 9 |
| SCK | 7 |
| A0–A19 | GPIO1–GPIO20 |
| DAC1 / DAC2 | 17 / 18 |
| `LED_BUILTIN` | 15 |

> **Attenzione:** il variant Arduino assegna TX = GPIO39, che secondo [E] (p.22–23) è un pin JTAG
> (GPIO39–42). Da tenere presente se si usa la UART con quei pin.

## Pin di strapping ([E] p.29–30)

| GPIO | Default | Note |
| :--- | :--- | :--- |
| 0 | pull-up | download con GPIO0 = 0; anche pulsante BOOT |
| 45 | pull-down | VDD_SPI |
| 46 | pull-down | solo ingresso; download con GPIO46 = 0 |

## Pin da evitare

| GPIO | Motivo | Fonte |
| :--- | :--- | :--- |
| 0 | strapping + pulsante BOOT | [S][E] |
| 15 | LED di bordo | [S] |
| 19, 20 | USB D− / D+ | [S][E] |
| 26–32 | flash | [E] |
| 39–42 | JTAG | [E] |
| 43, 44 | UART0 (con cautela) | [E] |
| 45, 46 | strapping | [E] |

Sulla v1.0.0 la serigrafia di GPIO12 e GPIO13 era invertita (corretto a fine 2021).

## Assegnazione proposta per il progetto

Decisa in `specs/000-ambiente-e-board/design.md`.

| Funzione | GPIO |
| :--- | :--- |
| I2C SDA | 33 |
| I2C SCL | 35 |
| LED di stato | 15 |
| Pulsante (factory reset NVS) | 0 |

> **Delta S2 mini:** la specifica cita come esempio il GPIO0 per il pulsante; sull'S2 mini il GPIO0 è
> anche il pulsante BOOT e un pin di strapping. L'ESP32-S2 ha 2 controller I2C. Vedi
> [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Fonti

- Variant Arduino: https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h
- [S] Schematico v1.0.0: https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf
- Boot mode esptool: https://docs.espressif.com/projects/esptool/en/latest/esp32s2/advanced-topics/boot-mode-selection.html
- CircuitPython: https://circuitpython.org/board/lolin_s2_mini/
- [E] Espressif, ESP32-S2 Series Datasheet v1.9: https://documentation.espressif.com/esp32-s2_datasheet_en.pdf
  (p.22–23, 29–30)

## Vedi anche

- [Wemos S2 mini](wemos-s2-mini.md)
- [Cablaggio SCD41](cablaggio-scd41.md)
- [USB e download mode](usb-e-download-mode.md)
