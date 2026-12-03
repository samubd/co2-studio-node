# 000 — Ambiente di sviluppo e firmware base: design

**Stato:** in attesa di approvazione.
**Requisiti:** [requirements.md](requirements.md). **Target:** [ADR-0001](../../kb/decisions/0001-target-wemos-s2-mini.md).

## Decisioni da approvare

| ID | Decisione | Alternative scartate | Motivo |
| :--- | :--- | :--- | :--- |
| D1 | **PlatformIO Core (CLI) + framework Arduino** (core Arduino-ESP32 linea **3.3.x**, basato su ESP-IDF 5.x), versione della piattaforma **bloccata** in `platformio.ini`. | ESP-IDF nativo; Arduino IDE; core 4.0.0 (uscito da pochi giorni) | Tutto si fa da riga di comando, quindi gli agenti possono compilare, caricare e testare. Board `lolin_s2_mini` già supportata. Dal codice Arduino si possono usare le API ESP-IDF (TWDT, NVS, OTA, esp-mqtt). La libreria Sensirion ufficiale esiste per Arduino. Candidata: `platform = espressif32@8.0.0` (ufficiale, 2026-10-19, Arduino 3.3.12 / IDF 5.5.5); alternativa: pioarduino `55.03.313` (2026-11-17, Arduino 3.3.13). Il task T1 verifica che sia nel registry e che compili per `lolin_s2_mini`. |
| D2 | PlatformIO installato con lo **script ufficiale** `get-platformio.py` in `%USERPROFILE%\.platformio\penv` (ambiente Python isolato). | `pip install --user platformio` | Non tocca il Python di sistema. È lo stesso Core che userebbe l'estensione PlatformIO di VS Code, se vorrai installarla. |
| D3 | **Test unitari sul PC** con l'ambiente PlatformIO `native` + Unity. Richiede un compilatore C++: **MinGW-w64 (WinLibs) via `winget`**. | Test sulla board (`pio test` sul dispositivo) | I test sul PC girano in pochi secondi, senza board e senza i problemi di riconnessione della USB nativa. Gli agenti possono eseguirli in autonomia. |
| D4 | *(Anticipata per la spec 001)* Driver del sensore: **libreria ufficiale Sensirion `arduino-i2c-scd4x` v1.1.0**, versione bloccata, avvolta in un modulo nostro che conta errori CRC/NACK e scrive il log. | Driver scritto da noi | Copre tutti i comandi dell'SCD41, compresi quelli usati solo dal bring-up; verifica già il CRC-8 su ogni word e restituisce codici d'errore distinti. Meno codice da testare. |
| D5 | **Test sull'hardware automatizzati** con uno script Python (`pyserial`, già installato) che dialoga con la CLI. | Solo prove manuali da monitor seriale | Ogni step si può ripetere con un comando e il report si salva nella KB. |

## Struttura del repository

```text
firmware/                    progetto PlatformIO
  platformio.ini             env "bringup" (S2 mini) + env "native" (test sul PC)
  src/bringup/main.cpp       firmware di test (setup/loop, registrazione comandi)
  lib/cli/                   parser e dispatcher CLI in C++ puro (nessuna dipendenza Arduino)
  lib/board/board_pins.h     assegnazione pin del progetto
  test/test_cli/             test Unity del modulo CLI (env native)
tools/
  hil/hil_000.py             test automatico su hardware della spec 000
  hil/requirements.txt       dipendenze Python (pyserial)
  kb_lint.py                 controllo della KB (link, indice, frontmatter, lunghezza pagine)
```

L'env `bringup` compila solo `src/bringup/` (`build_src_filter`). Il firmware di produzione avrà più avanti
un suo env e una sua cartella in `src/`, e condividerà i moduli in `lib/`.

## Pin (proposti in [pinout](../../kb/hardware/pinout.md))

| Funzione | GPIO | Note |
| :--- | :---: | :--- |
| I2C SDA | 33 | default Arduino della board |
| I2C SCL | 35 | default Arduino della board |
| LED di stato | 15 | LED on-board, attivo alto |
| Pulsante | 0 | pulsante BOOT on-board, attivo basso, pull-up esterno 10 kΩ |

Bus I2C a 100 kHz di default; 400 kHz impostabile da CLI.

## Protocollo della CLI

- Un comando per riga, terminata da `\n` (accettato anche `\r\n`), massimo 128 caratteri, nessuna eco.
- Risposta: zero o più righe di dati `chiave=valore`, poi **una** riga finale: `OK` oppure `ERR <codice> <messaggio>`.
- Le righe che iniziano con `#` sono messaggi spontanei (banner, log) e non fanno parte di una risposta.
- Codici d'errore: `1` comando sconosciuto, `2` argomenti non validi, `3` riga troppo lunga, `10+` errori hardware (es. `10` errore I2C).

| Comando | Dati restituiti |
| :--- | :--- |
| `help` | `cmd=<nome>` per ogni comando |
| `info` | `fw_version`, `chip_model`, `chip_revision`, `cores`, `cpu_mhz`, `flash_size`, `psram_size`, `mac`, `heap_free`, `reset_reason`, `idf_version`, `arduino_version` |
| `led on` / `led off` / `led blink [periodo_ms]` | `led=<stato>` |
| `button` | `button=pressed` oppure `button=released` |
| `i2c scan` | `addr=0x..` per ogni dispositivo, poi `count=<n>`, `elapsed_ms=<t>` |
| `i2c freq <hz>` | `freq=<hz>` (ammessi 100000 e 400000) |
| `reboot` | `OK`, poi riavvio |

Il modulo `lib/cli` riceve le righe e scrive l'output tramite una funzione passata dall'esterno, quindi si testa sul
PC senza Arduino. `main.cpp` lo collega alla USB CDC (`Serial`).

## Console USB

`Serial` è la USB CDC nativa (`ARDUINO_USB_CDC_ON_BOOT=1`, già attivo nella definizione della board). All'avvio
il firmware attende l'host per al massimo 3 s, poi stampa il banner `#`. Il loop non blocca mai: il lampeggio del
LED usa `millis()`.

## Test automatico su hardware (`tools/hil/hil_000.py`)

- Trova la porta cercando VID:PID `303A:80C2` (oppure `--port COM56`).
- Esegue i controlli di REQ-000-04…09. `info` viene confrontato con la [scheda della board](../../kb/hardware/wemos-s2-mini.md).
  Se si chiede `reboot`, lo script attende che la porta si ricolleghi.
- LED e pulsante chiedono conferma all'utente (`--interactive`); senza questa opzione risultano `MANUAL`.
- Scrive il report in `kb/tests/000-hil-report-<data>.md`: tabella requisito → `PASS`/`FAIL`/`MANUAL` + estratto del log.

## Registrazione e commit

- Esito di ogni task in `kb/tests/000-ambiente-e-board.md` (data, test eseguito, esito, evidenza) e una voce in `kb/log.md`.
- Un commit per ogni task chiuso (codice + KB); push alla fine della spec.

## Rischi

| Rischio | Mitigazione |
| :--- | :--- |
| Dopo il flash la S2 resta in download mode e serve premere RST | Verificato nel task T4 e documentato in [USB e download mode](../../kb/hardware/usb-e-download-mode.md). |
| La porta COM cambia o sparisce al reset | Lo script cerca la porta per VID:PID e riprova la connessione. |
| La versione della piattaforma PlatformIO cambia | Versione bloccata in `platformio.ini`. |
