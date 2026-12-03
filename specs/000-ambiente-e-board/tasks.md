# 000 — Ambiente di sviluppo e firmware base: task

**Stato:** approvata (2026-12-03). Design: [design.md](design.md).

Lo sviluppo e il test di ogni task sono affidati all'agente indicato; il modello principale rivede. Un task è
chiuso quando il test è passato e l'esito è registrato in `kb/tests/000-ambiente-e-board.md` e in `kb/log.md`;
poi si fa un commit.

| # | Task | Requisiti | Agente | Test che chiude il task | Documentazione KB | Serve l'utente? |
| :-: | :--- | :--- | :--- | :--- | :--- | :---: |
| T1 | Scegliere la versione di ESP-IDF (date di fine supporto); installarla in WSL con `install.sh esp32s2,linux`; installare `esptool` su Windows; scrivere `tools/idf.ps1` e `tools/flash.ps1`. | 01 | Sonnet | Da un terminale Windows: `tools/idf.ps1 --version` ed `esptool version` rispondono; `hello_world` compila per `esp32s2`; tempo di build annotato. | `firmware/toolchain.md` | Conferma dell'installazione (eventuale `sudo apt` in WSL) |
| T2 | Creare la struttura `firmware/` (componenti vuoti, progetto `bringup`, `sdkconfig.defaults`, `partitions.csv`) con un `main.c` minimo: banner + LED che lampeggia + `ping` → `OK`. | 02 | Sonnet | `idf.py build` del progetto `bringup` senza errori. | `firmware/struttura-progetto.md`, `firmware/build-e-flash.md` | — |
| T3 | Primo flash (download mode manuale), poi un secondo flash senza pulsanti. | 03, 04 | Sonnet | Dopo il flash la porta USB della board ricompare; `ping` → `OK`. Annotato se serve premere RST. | `firmware/build-e-flash.md`, `hardware/usb-e-download-mode.md` | **Sì:** BOOT + RST |
| T4 | Componente `cli` (lettura righe, `esp_console`, formato `OK`/`ERR`, `help`), scritto test-first; test Unity in `test_host` (target `linux`). | 04, 06, 10 | Sonnet | Test sul PC tutti verdi (riga vuota, comando sconosciuto → `ERR 1`, argomenti errati → `ERR 2`, riga troppo lunga → `ERR 3`, `\r\n`, `help`); poi flash, prova di `help` sulla board e 5 cicli di chiusura/riapertura della porta con `ping` → `OK` (REQ-000-04). | `firmware/cli-protocollo.md`, `firmware/test-unitari.md` | — |
| T5 | Comandi `info`, `led`, `button`, `reboot`. | 05, 07, 08 | Sonnet | Su board: `info` coerente con la scheda della board; variante del chip (PSRAM sì/no) determinata. | aggiornare `hardware/wemos-s2-mini.md` | **Sì:** guardare il LED, premere il pulsante |
| T6 | Componente `i2c_bus`: init sui pin del design, `i2c scan`, `i2c freq`. | 09 | Sonnet | Con l'SCD41 cablato: 20 scansioni consecutive trovano `0x62`, ognuna in < 2 s; cambio 100 ↔ 400 kHz → `OK`. | `firmware/i2c.md` | Sensore cablato |
| T7 | Script `tools/hil/hil_000.py` + report automatico. | 11 | Sonnet | Esecuzione completa: tutti `PASS`, i `MANUAL` confermati dall'utente; report salvato in `kb/tests/`. | `kb/tests/000-hil-report-<data>.md` | **Sì:** conferme |
| T8 | Script `tools/kb_lint.py` (link rotti ignorando il codice, pagine fuori indice, frontmatter, pagine > 150 righe); lint della KB; aggiornare `specs/README.md`; push. | 12 | Haiku | `python tools/kb_lint.py` → 0 errori. | `kb/log.md` (voce `lint`) | — |

Ordine: T1 → T2 → T3 → T4 → T5 → T6 → T7 → T8.
