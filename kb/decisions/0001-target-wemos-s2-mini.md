---
titolo: ADR-0001 — Target hardware Wemos S2 mini (ESP32-S2) al posto dell'ESP32-S3
tag: [decisione, hardware, esp32-s2]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.2, https://www.wemos.cc/en/latest/s2/s2_mini.html, https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf, https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h]
aggiornato: 2026-12-03
stato: bozza
---

# ADR-0001 — Target hardware: Wemos S2 mini (ESP32-S2)

- **Stato della decisione:** accettata (scelta dell'utente, 2026-12-03).
- **Stato delle conseguenze:** bozza, da verificare con le spec 000 e 001.

## Contesto

La specifica originale è scritta per un **ESP32-S3**. L'utente ha scelto di usare una **Wemos (LOLIN) S2 mini**,
basata su **ESP32-S2**. Ogni requisito che dipende dalla MCU o dalla board va quindi riletto.

## Decisione

Il target di tutto il progetto (bring-up e produzione) è la **Wemos S2 mini**. La specifica originale resta
la fonte dei requisiti funzionali; le differenze sotto prevalgono su di essa.

## Conseguenze (differenze rispetto alla specifica)

| Area | Specifica (ESP32-S3) | Wemos S2 mini | Impatto e azione |
| :--- | :--- | :--- | :--- |
| CPU | dual-core | **single-core** Xtensa LX7, 240 MHz | Wi-Fi, MQTT, web server e polling del sensore condividono un core: nessun loop bloccante, nessun pinning dei task. TWDT da tarare sul core unico. |
| Bluetooth | non usato | assente sull'ESP32-S2 (solo Wi-Fi 802.11 b/g/n) [S2] | Nessun impatto: il provisioning è via SoftAP. |
| Memoria | non specificata | 320 KB SRAM; PSRAM **assente (S2FH4) o 2 MB (S2FN4R2)** secondo il lotto [S2][W] | Variante reale da leggere con `info` (REQ-000-05). Dimensionare buffer e web server senza contare sulla PSRAM. |
| Controller I2C | non specificato | 2 controller I2C [S2] | Sufficiente: ne serve uno. |
| Flash | ≥ 4 MB, dual-OTA + filesystem | 4 MB | Requisito soddisfatto; la tabella partizioni (2 app OTA + LittleFS) va dimensionata con cura. |
| Alimentazione | LDO 3.3 V da **800 mA–1 A** | **ME6211C33** (SOT23-5): **500 mA** typ, 600 mA massimo assoluto [ME] | **Rischio principale.** Nel caso peggiore il picco IR dell'SCD41 (205 mA max [SCD]) e il picco Wi-Fi TX 802.11b a 19.5 dBm (310 mA [S2]) sommano **515 mA**, più del regolatore. Mitigazioni, in ordine di preferenza: (1) **LDO 3.3 V separato per il sensore** alimentato da VBUS, come raccomanda il datasheet SCD4x [SCD]; (2) limitare la potenza TX del Wi-Fi (802.11n a 13 dBm ≈ 200 mA [S2]); (3) condensatori 100 µF + 100 nF vicino al sensore. Verifica in REQ-001-03. Vedi [alimentazione](../hardware/alimentazione.md). |
| Livelli I2C | GPIO 3.3 V compatibili | Il sensore va alimentato a **3.3 V** | Con il sensore a 5 V la soglia VIH è 0.65·VDD = 3.25 V: un bus a 3.3 V ha solo 50 mV di margine [SCD]. Pull-up a 5 V vietati: l'ESP32-S2 tollera al massimo 3.6 V sui pin [S2]. |
| USB / console | non specificata | USB **nativa** (GPIO19/20), nessun convertitore USB-UART; Arduino VID:PID 303A:80C2 | Console e CLI su USB CDC. Al reset la porta USB si ricollega: i messaggi di boot possono andare persi, servono comandi su richiesta (`info`). Il primo flash può richiedere la procedura manuale BOOT + RST. Vedi [USB e download mode](../hardware/usb-e-download-mode.md). |
| Pulsante | "es. GPIO0", factory reset > 5 s | Pulsante BOOT già presente su **GPIO0** (pull-up 10 kΩ) | Si usa quello on-board. Attenzione: GPIO0 è un pin di strapping, premuto al reset fa entrare in download mode. |
| LED di stato | 1 LED | LED on-board su **GPIO15**, attivo alto | Si usa quello on-board. |
| I2C | SDA/SCL non specificati | Default Arduino: **SDA = GPIO33, SCL = GPIO35** | Proposti come pin del progetto; decisione nel design della spec 000. |
| Pin da evitare | — | GPIO0, GPIO45, GPIO46 (strapping); GPIO19/20 (USB); GPIO26–32 (flash); GPIO39–42 (JTAG); GPIO43/44 (UART0, con cautela); GPIO15 (LED) [S2] | Da non usare per il sensore. Vedi [pinout](../hardware/pinout.md). |

## Punti ancora da verificare

- Variante del chip montata sulla nostra board (con o senza PSRAM): spec 000, task T6.
- Comportamento della porta COM dopo il flash e se serve premere RST: spec 000, task T4.
- Modulo SCD41 usato (sensore nudo o breakout, con o senza regolatore e pull-up): da chiedere all'utente.
- Protezione termica del ME6211 (non citata nel datasheet).

## Fonti

- [SCD] Sensirion, *SCD4x Datasheet* v1.5 (luglio 2023): Tab. 4 correnti, p. 4 livelli logici, p. 5 LDO separato raccomandato — https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf
- [S2] Espressif, *ESP32-S2 Series Datasheet* v1.9: p. 11 varianti, p. 29–30 strapping, p. 48 limiti, p. 51 Tab. 5-7 correnti Wi-Fi — https://documentation.espressif.com/esp32-s2_datasheet_en.pdf
- [ME] Microne, *ME6211* datasheet V20, p. 1, 5, 9 — https://static.chipdip.ru/lib/787/DOC012787341.pdf
- [W] Wemos, pagina e schematico S2 mini v1.0.0 — https://www.wemos.cc/en/latest/s2/s2_mini.html

## Vedi anche

- [Wemos S2 mini](../hardware/wemos-s2-mini.md)
- [Pinout](../hardware/pinout.md)
- [Alimentazione](../hardware/alimentazione.md)
- [Spec 000 — ambiente e board](../../specs/000-ambiente-e-board/requirements.md)
