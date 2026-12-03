---
titolo: Wemos S2 mini — scheda tecnica
tag: [hardware, wemos-s2-mini, esp32-s2]
fonti: [https://www.wemos.cc/en/latest/s2/s2_mini.html, https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf, https://circuitpython.org/board/lolin_s2_mini/, https://raw.githubusercontent.com/platformio/platform-espressif32/develop/boards/lolin_s2_mini.json, https://documentation.espressif.com/esp32-s2_datasheet_en.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# Wemos S2 mini — scheda tecnica

Board di sviluppo con ESP32-S2, target reale del progetto al posto dell'ESP32-S3 citato nella specifica.

## Caratteristiche della board

| Parametro | Valore | Fonte |
| :--- | :--- | :--- |
| Chip | ESP32-S2FH4 (4 MB flash, nessuna PSRAM) | [W], [S] |
| Chip (altra fonte) | ESP32-S2FN4R2 (4 MB flash + 2 MB PSRAM) | [C] |
| Connettore | USB-C | [W] |
| I/O digitali | 27 | [W] |
| Dimensioni | 34,3 × 25,4 mm | [W] |
| Regolatore 3,3 V | ME6211C33 (U2) | [S] |
| LED | GPIO15, attivo alto | [S] |
| Pulsanti | SW2 = GPIO0/BOOT, SW1 = EN/RST | [S] |

[W] e [S] indicano S2FH4, [C] indica S2FN4R2: sono revisioni o lotti diversi. La variante reale si
determina con il comando `info` della spec 000.

## ESP32-S2 ([E])

| Parametro | Valore |
| :--- | :--- |
| CPU | single-core Xtensa LX7 fino a 240 MHz |
| Memoria | 320 KB SRAM, 128 KB ROM, 16 KB RTC |
| Varianti (Tab. 1-1) | S2FH4 = 4 MB flash senza PSRAM; S2FN4R2 = 4 MB flash + 2 MB PSRAM |
| Wireless | solo Wi-Fi 802.11 b/g/n; **niente Bluetooth** |
| Controller I2C | 2 |
| Massimo assoluto sui pin | 3,6 V |

Pin di strapping e pin da evitare: [pinout](pinout.md). Corrente di picco Wi-Fi TX:
[alimentazione](alimentazione.md).

> **Delta S2 mini:** rispetto alla specifica (ESP32-S3) l'S2 è single-core, senza Bluetooth, con 4 MB di
> flash e, a seconda della variante, senza PSRAM. Vedi
> [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Fonti

- [W] https://www.wemos.cc/en/latest/s2/s2_mini.html
- [S] https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf
- [C] https://circuitpython.org/board/lolin_s2_mini/
- [P] https://raw.githubusercontent.com/platformio/platform-espressif32/develop/boards/lolin_s2_mini.json
- [E] Espressif, ESP32-S2 Series Datasheet v1.9: https://documentation.espressif.com/esp32-s2_datasheet_en.pdf
  (p.2–4, 11, 34, 42, 48)

## Vedi anche

- [Pinout](pinout.md)
- [Alimentazione](alimentazione.md)
- [Cablaggio SCD41](cablaggio-scd41.md)
- [USB e download mode](usb-e-download-mode.md)
- [Stack tecnologico](../firmware/stack-tecnologico.md)
