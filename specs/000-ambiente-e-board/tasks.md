# 000 — Ambiente di sviluppo e firmware base: task

**Stato:** in attesa di approvazione. Design: [design.md](design.md).

Regole per ogni task: lo sviluppo e il test sono affidati all'agente indicato; il modello principale rivede.
Il task si chiude quando il test è passato e l'esito è registrato in `kb/tests/000-ambiente-e-board.md` e in `kb/log.md`.
Poi si fa un commit.

| # | Task | Requisiti | Agente | Test che chiude il task | Documentazione KB | Serve l'utente? |
| :-: | :--- | :--- | :--- | :--- | :--- | :---: |
| T1 | Installare PlatformIO Core con `get-platformio.py`; scegliere e annotare la versione della piattaforma (linea Arduino core 3.3.x). | 01 | Haiku | `pio --version` risponde; versione scelta motivata. | `firmware/toolchain.md` | — |
| T2 | Installare MinGW-w64 (WinLibs) con `winget`. | 10 | Haiku | `g++ --version` risponde; un `hello.cpp` compila ed esegue. | `firmware/toolchain.md` | Conferma dell'installazione |
| T3 | Creare il progetto `firmware/` (env `bringup` + `native`, `board_pins.h`) con un `main.cpp` minimo: banner + LED che lampeggia + risposta `OK` al comando `ping`. | 02 | Sonnet | `pio run -e bringup` termina senza errori; versioni di core e IDF annotate. | `firmware/struttura-progetto.md`, `firmware/build-e-flash.md` | — |
| T4 | Primo flash sulla board (download mode manuale), poi un secondo flash senza pulsanti (1200 bps touch). | 03, 04 | Sonnet | Dopo il flash la porta `303A:80C2` ricompare; `ping` → `OK`. Annotato se serve premere RST. | `firmware/build-e-flash.md`, `hardware/usb-e-download-mode.md` | **Sì:** BOOT + RST |
| T5 | Modulo `lib/cli` (parser, dispatcher, formato risposte), scritto test-first. | 06, 10 | Sonnet | `pio test -e native` tutto verde: riga vuota, comando sconosciuto → `ERR 1`, argomenti, riga troppo lunga → `ERR 3`, `\r\n`, `help`. | `firmware/cli-protocollo.md` | — |
| T6 | Comandi `info`, `led`, `button`, `reboot` sulla board. | 05, 07, 08 | Sonnet | Build + flash; `info` coerente con la scheda della board; variante del chip (PSRAM sì/no) determinata. | aggiornare `hardware/wemos-s2-mini.md` (fatti verificati) | **Sì:** guardare il LED, premere il pulsante |
| T7 | Bus I2C: init sui pin del design, `i2c scan`, `i2c freq`. | 09 | Sonnet | Scansione vuota in < 2 s; 20 scansioni consecutive senza blocchi; cambio 100 ↔ 400 kHz → `OK`. | `firmware/i2c.md` | — |
| T8 | Script `tools/hil/hil_000.py` + report automatico. | 11 | Sonnet | Esecuzione completa: tutti `PASS`, i `MANUAL` confermati dall'utente; report salvato in `kb/tests/`. | `kb/tests/000-hil-report-<data>.md` | **Sì:** conferme |
| T9 | Script `tools/kb_lint.py` (link rotti, pagine fuori indice, frontmatter, pagine > 150 righe); lint della KB; aggiornare `specs/README.md`; push. | 12 | Haiku | `python tools/kb_lint.py` → 0 errori. | `kb/log.md` (voce `lint`) | — |

Ordine: T1 → T2 → T3 → T4 → T5 → T6 → T7 → T8 → T9. T2 e T5 possono andare in parallelo a T3/T4.
