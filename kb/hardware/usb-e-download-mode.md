---
titolo: USB nativa e download mode
tag: [hardware, usb, flash]
fonti: [../tests/000-ambiente-e-board.md, https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf, https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h, https://raw.githubusercontent.com/platformio/platform-espressif32/develop/boards/lolin_s2_mini.json, https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/cdc_dfu_flash.html, https://circuitpython.org/board/lolin_s2_mini/]
aggiornato: 2026-12-03
stato: verificato
---

# USB nativa e download mode

## USB nativa

- Nessun convertitore USB-UART: D+/D− sono sui GPIO20/GPIO19 [S].
- VID:PID con firmware Arduino: `303A:80C2` [V][P].
- Sul PC di sviluppo la board appare come COM56 con il firmware di fabbrica (osservato il 2026-12-03).
- Il board json PlatformIO ha già USB CDC on boot attivo [P].

> **Delta S2 mini:** la specifica non cita la USB nativa; sull'S2 mini è l'unica porta seriale e il
> numero COM cambia fra firmware e download mode. Vedi
> [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Upload con PlatformIO

Upload a 921600 baud con "1200 bps touch" per entrare in download mode [P].

## Comportamento osservato (2026-12-03, esptool 5.7.0, Windows 11)

**Il PID `303A:0002` è condiviso fra la download mode della ROM e l'app IDF con `CONFIG_ESP_CONSOLE_USB_CDC`**
(la console CDC di IDF usa lo stack USB della ROM). Il PID quindi **non** dice in che stato è la board. Criterio
affidabile: inviare `ping\n`; se risponde `OK` gira l'app. Il numero COM cambia a ogni enumerazione.

**Il numero di serie USB aiuta solo in parte.** Download mode entrata **da hardware** (BOOT+RST): la ROM si
presenta con `SER=0` (COM57). Download mode richiesta **dall'app** (sequenza DTR/RTS, vedi sotto): la console IDF
attiva la "USB persist", quindi la board resta su **COM58 con `SER=<MAC>`**, come l'app, ma non risponde a `ping`.
Il criterio resta `ping`. Osservato il 2026-12-03:

- BOOT+RST accidentale → COM57 `SER=0`; uscita senza pulsanti con
  `python -m esptool --chip esp32s2 -p COM57 --after hard-reset chip-id` (esptool 5.7: "Hard resetting with a
  watchdog", nessun codice 43) → app su COM58, `OK`.
- Subito dopo, una verifica con un vecchio script che impostava RTS **dopo** `open()` ha rimandato la board in
  download mode restando su COM58: tutta la prova HIL successiva è fallita fino al `reboot` dello script
  ([troubleshooting](../troubleshooting/console-muta-riavvio-da-rts.md)). Usare solo `tools/hil/serial_console.py`.

| Fase | Porta | VID:PID | Note |
| :--- | :--- | :--- | :--- |
| Firmware di fabbrica | COM56 | `303A:80C2` | composito, `SER=0` |
| Primo `flash.ps1` su COM56 | COM56 sparisce | | esptool: `PermissionError(13)` all'apertura; la board è entrata **da sola** in download mode (senza pulsanti) |
| Download mode (ROM) | COM57 | `303A:0002` | flash OK, hash verificati |
| Dopo `--after watchdog-reset` (primo flash) | nessuna | `VID_0000&PID_0003` | codice 43 "richiesta descrittore configurazione non riuscita"; uscita solo con RST dell'utente |
| App in esecuzione, dopo RST | COM58 | `303A:0002`, `SER=84:F7:03:D7:B7:78` | `ping` → `OK`, `pippo` → `ERR 1 unknown_command` |
| **Secondo flash dall'app (COM58), senza pulsanti, `--after hard-reset`** | COM58 | `303A:0002` | esptool entra da solo in download mode (sequenza DTR/RTS sulla console USB CDC), flash OK; dopo ~5 s la porta c'è, `ping` → `OK`, nessun codice 43 |

Quindi la diagnosi iniziale "hard-reset lascia la board in download mode" era **sbagliata**: si basava sul PID 0002,
che è lo stesso dell'app. Con `hard-reset` l'app riparte e la board si ripresenta da sola.
`watchdog-reset` non è stato riprovato dopo la correzione (rischio di stato 43 non recuperabile senza pulsanti): il
codice 43 del primo flash resta senza spiegazione certa. Il default di `tools/flash.ps1` è `hard-reset`.

### Banner e log di avvio

Il banner `# co2-studio-node bringup ...` **va perso** se all'avvio nessun terminale è aperto sulla porta (la USB si
ricollega a ogni reset). Si ricevono solo frammenti dei log senza newline. I test HIL non devono contare sul banner:
la versione si legge con un comando (`info`, T5).

### Interfaccia `MI_02` "ESP32-S2" in stato Error

Il composito `303A:0002` espone CDC (`MI_00`, COM, stato OK) e `MI_02` (interfaccia DFU della ROM, senza driver:
Gestione dispositivi la mostra in Error). Osservato: flash e console funzionano con `MI_02` in Error, quindi è
innocua per esptool e per la console. Si risolverebbe solo installando un driver WinUSB (Zadig) per usare `dfu-util`.

## DTR/RTS e console IDF

La console USB CDC di IDF usa DTR/RTS come l'auto-reset di esptool: un fronte di discesa di RTS riavvia la board
(DTR=1 → download mode, DTR=0 → riavvio normale, dopo ~50 ms). Chi apre la porta deve impostare **DTR=1 e RTS=0
prima di `open()`** e non alzare mai RTS, anche in chiusura; altrimenti la board finisce in download mode e sembra
"muta". Verificato: [console muta](../troubleshooting/console-muta-riavvio-da-rts.md); codice in
`tools/hil/serial_console.py`.

## Download mode manuale

1. Tenere premuto BOOT (GPIO0).
2. Premere e rilasciare RESET.
3. Rilasciare BOOT.

[U][C]. Non è stata necessaria per i flash di T3 (la board è entrata da sola in download mode, sia dal firmware di
fabbrica sia dall'app). Serve come ripiego se la board non enumera (es. codice 43): in quel caso solo RST.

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
