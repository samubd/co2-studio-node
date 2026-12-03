# 000 — Ambiente di sviluppo e firmware base: design

**Stato:** approvato (2026-12-03; rivisto dopo [ADR-0002](../../kb/decisions/0002-framework-esp-idf-nativo.md): ESP-IDF nativo).
**Requisiti:** [requirements.md](requirements.md). **Target:** [ADR-0001](../../kb/decisions/0001-target-wemos-s2-mini.md).

## Decisioni

| ID | Decisione | Motivo |
| :--- | :--- | :--- |
| D1 | **ESP-IDF nativo** (C, `idf.py`, CMake), versione bloccata. Candidate: ultima patch della linea 5.5 oppure 6.x; si sceglie in T1 confrontando le date di fine supporto. | Vedi ADR-0002. |
| D2 | **Toolchain ibrida.** ESP-IDF installato **in WSL2** (Ubuntu 24.04, già presente) con lo script ufficiale `install.sh`. Flash e monitor **da Windows** con `esptool` (pip) usando i file generati dalla build (`flash_args`). Script `tools/idf.ps1` (lancia `idf.py` in WSL sulla cartella del repo) e `tools/flash.ps1` (esptool su Windows). | Linux è la piattaforma principale di IDF; build più veloci. Niente passthrough USB verso WSL (`usbipd`), scomodo con la USB nativa dell'S2 che si ricollega a ogni reset. Agenti e utente usano gli stessi comandi da un terminale Windows. |
| D3 | **Console su USB CDC** (`CONFIG_ESP_CONSOLE_USB_CDC`), CLI basata su **`esp_console`** (registrazione e parsing dei comandi). La lettura delle righe è nostra: niente prompt né eco, così l'output resta leggibile da uno script. Il componente sarà riusato dal firmware di produzione per provisioning e diagnostica ([ADR-0003](../../kb/decisions/0003-configurazione-v1-senza-web-ui.md)). | Meno codice nostro da testare; formato delle risposte sotto controllo. |
| D4 | **Test unitari sul PC** in WSL con il target `linux` di IDF, per la logica che non tocca l'hardware (lettura righe, formato `OK`/`ERR`, mappatura errori). Ciò che tocca l'hardware si verifica sulla board con lo script HIL (D6). | Test in pochi secondi, senza board: gli agenti li eseguono in autonomia a ogni modifica. |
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
  test_host/                 progetto IDF (target linux) con i test Unity della logica pura
tools/
  idf.ps1                    wrapper: lancia idf.py dentro WSL sulla cartella del repo
  flash.ps1                  flash da Windows con esptool usando flash_args della build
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
| Pulsante | 0 | pulsante BOOT on-board, attivo basso; pull-up interno abilitato dal firmware (sulla S2 mini GPIO0 senza pull legge "premuto", T5) |

Bus I2C a 100 kHz di default; 400 kHz impostabile da CLI. Pull-up interne attive solo come riserva: quelle vere
sono sul modulo del sensore (modulo TENSTAR: 10 kΩ, vedi [cablaggio](../../kb/hardware/cablaggio-scd41.md)) o esterne
da 4.7 kΩ. Con 10 kΩ il tempo di salita a 400 kHz è al limite: in T6 un errore a 400 kHz si registra e si valuta
(pull-up esterne più forti), non blocca la spec, perché il default resta 100 kHz.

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
| Dopo il flash la S2 resta in download mode e serve premere RST | Verificato in T3: con `--after hard-reset` l'app riparte da sola; il PID 0002 è lo stesso per ROM e app, quindi lo stato si verifica con `ping`. Vedi [USB e download mode](../../kb/hardware/usb-e-download-mode.md). |
| La console "muta" dopo la riapertura della porta: un host che alza e poi abbassa RTS riavvia la board in download mode (trovato in T3, [troubleshooting](../../kb/troubleshooting/console-muta-riavvio-da-rts.md)) | Gli script aprono la porta solo con `tools/hil/serial_console.py` (DTR=1/RTS=0 prima di `open()`); T4 e lo script HIL verificano più cicli di chiusura e riapertura. |
| La porta COM cambia o sparisce al reset | Lo script cerca la porta per VID:PID e riprova la connessione. |
| WSL ha 3.8 GB di RAM: una build con 20 job paralleli può esaurirla | Limitare i job di ninja nel wrapper; se non basta, l'utente può alzare la memoria in `.wslconfig`. |
| Build lenta perché i sorgenti stanno su `D:\` (accesso da WSL tramite `/mnt/d`) | Cartella di build nel filesystem Linux (`idf.py -B ~/build/<progetto>`); `tools/flash.ps1` legge i binari da lì. Si misura in T1/T2. |
