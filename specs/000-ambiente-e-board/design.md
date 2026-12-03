# 000 — Ambiente di sviluppo e firmware base: design

**Stato:** in attesa di approvazione (rivisto dopo [ADR-0002](../../kb/decisions/0002-framework-esp-idf-nativo.md): ESP-IDF nativo).
**Requisiti:** [requirements.md](requirements.md). **Target:** [ADR-0001](../../kb/decisions/0001-target-wemos-s2-mini.md).

## Decisioni

| ID | Decisione | Motivo |
| :--- | :--- | :--- |
| D1 | **ESP-IDF nativo** (C, `idf.py`, CMake), versione bloccata. Candidate: ultima patch della linea 5.5 oppure 6.x; si sceglie in T1 confrontando le date di fine supporto. | Vedi ADR-0002. |
| D2 | Installazione con l'**installer ufficiale Espressif** per Windows. Uno script `tools/idf.ps1` attiva l'ambiente e lancia `idf.py`. | Agenti e utente usano lo stesso comando da qualsiasi terminale, senza dover attivare l'ambiente a mano. |
| D3 | **Console su USB CDC** (`CONFIG_ESP_CONSOLE_USB_CDC`), CLI basata su **`esp_console`** (registrazione e parsing dei comandi). La lettura delle righe è nostra: niente prompt né eco, così l'output resta leggibile da uno script. | Meno codice nostro da testare; formato delle risposte sotto controllo. |
| D4 | **Test unitari Unity sulla board** con una test app IDF dedicata. | È il percorso ufficiale IDF; i test sul PC con target `linux` non funzionano su Windows. |
| D5 | *(Per la spec 001)* Driver del sensore: **`embedded-i2c-scd4x` v1.2.0** di Sensirion come componente, HAL nostro su `driver/i2c_master.h`. | Driver ufficiale con CRC-8 su ogni word e codici d'errore distinti. |
| D6 | **Test automatici su hardware** con uno script Python (`pyserial`, già installato) che dialoga con la CLI. | Ogni step si ripete con un comando e il report finisce nella KB. |

## Struttura del repository

```text
firmware/
  components/                componenti condivisi fra bring-up, test e (in futuro) produzione
    board/                   pin del progetto, LED, pulsante
    cli/                     lettura righe da USB CDC, esp_console, formato OK/ERR
    i2c_bus/                 init del bus, scan, cambio frequenza
  bringup/                   progetto IDF del firmware di test
    CMakeLists.txt           EXTRA_COMPONENT_DIRS = ../components
    sdkconfig.defaults       target esp32s2, console USB CDC, flash 4 MB, partizioni
    partitions.csv
    main/main.c              registrazione dei comandi e loop
  test_app/                  progetto IDF con i test Unity dei componenti
tools/
  idf.ps1                    wrapper: attiva ESP-IDF e lancia idf.py
  hil/hil_000.py             test automatico su hardware della spec 000
  hil/requirements.txt       dipendenze Python (pyserial)
  kb_lint.py                 controllo della KB
```

Il firmware di produzione sarà un altro progetto IDF (`firmware/app/`) che riusa `firmware/components/`.
`sdkconfig` (generato) resta fuori dal repo; si versionano solo `sdkconfig.defaults` e `partitions.csv`.

## Pin (vedi [pinout](../../kb/hardware/pinout.md) e [cablaggio](../../kb/hardware/cablaggio-scd41.md))

| Funzione | GPIO | Note |
| :--- | :---: | :--- |
| I2C SDA | 33 | |
| I2C SCL | 35 | |
| LED di stato | 15 | LED on-board, attivo alto |
| Pulsante | 0 | pulsante BOOT on-board, attivo basso, pull-up esterno 10 kΩ |

Bus I2C a 100 kHz di default; 400 kHz impostabile da CLI. Pull-up interne attive solo come riserva: quelle vere
sono sul modulo del sensore o esterne da 4.7 kΩ.

## Protocollo della CLI

- Un comando per riga, terminata da `\n` (accettato anche `\r\n`), massimo 128 caratteri, nessuna eco, nessun prompt.
- Risposta: zero o più righe `chiave=valore`, poi **una** riga finale: `OK` oppure `ERR <codice> <messaggio>`.
- Le righe che iniziano con `#` sono messaggi spontanei (banner, log di IDF) e non fanno parte di una risposta.
- Codici d'errore: `1` comando sconosciuto, `2` argomenti non validi, `3` riga troppo lunga, `10+` errori hardware (es. `10` errore I2C).

| Comando | Dati restituiti |
| :--- | :--- |
| `help` | `cmd=<nome>` per ogni comando |
| `ping` | nessuno |
| `info` | `fw_version`, `chip_model`, `chip_revision`, `cores`, `cpu_mhz`, `flash_size`, `psram_size`, `mac`, `heap_free`, `reset_reason`, `idf_version` |
| `led on` / `led off` / `led blink [periodo_ms]` | `led=<stato>` |
| `button` | `button=pressed` oppure `button=released` |
| `i2c scan` | `addr=0x..` per ogni dispositivo, poi `count=<n>`, `elapsed_ms=<t>` |
| `i2c freq <hz>` | `freq=<hz>` (ammessi 100000 e 400000) |
| `reboot` | `OK`, poi riavvio |

I log di IDF (`ESP_LOGx`) escono sulla stessa console: un hook (`esp_log_set_vprintf`) li prefissa con `#`.

## Test automatico su hardware (`tools/hil/hil_000.py`)

- Trova la porta per VID:PID (Espressif `303A`), oppure `--port COM56`.
- Esegue i controlli di REQ-000-04…09. `info` viene confrontato con la [scheda della board](../../kb/hardware/wemos-s2-mini.md); dopo `reboot` lo script aspetta che la porta si ricolleghi.
- LED e pulsante chiedono conferma all'utente (`--interactive`); senza questa opzione risultano `MANUAL`.
- Scrive il report in `kb/tests/000-hil-report-<data>.md`: tabella requisito → `PASS`/`FAIL`/`MANUAL` + estratto del log.

## Registrazione e commit

- Esito di ogni task in `kb/tests/000-ambiente-e-board.md` (data, test, esito, evidenza) e una voce in `kb/log.md`.
- Un commit per ogni task chiuso (codice + KB); push alla fine della spec.

## Rischi

| Rischio | Mitigazione |
| :--- | :--- |
| Dopo il flash la S2 resta in download mode e serve premere RST | Verificato in T4 e documentato in [USB e download mode](../../kb/hardware/usb-e-download-mode.md). |
| La porta COM cambia o sparisce al reset | Lo script cerca la porta per VID:PID e riprova la connessione. |
| Build lente su Windows (antivirus) | Se serve, esclusione di Defender per la cartella di IDF e per `firmware/*/build`, da concordare con l'utente. |
