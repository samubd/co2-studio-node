---
titolo: Test spec 000 — ambiente e board
tag: [test, spec-000, toolchain]
fonti: [../specs/000-ambiente-e-board/tasks.md, firmware/toolchain.md]
aggiornato: 2026-12-03
stato: bozza
---

# Esiti dei test — spec 000

| Task | Data | Test | Esito | Evidenza |
| :--- | :--- | :--- | :--- | :--- |
| T1 | 2026-12-03 | `powershell -File tools/idf.ps1 --version`; `python -m esptool version`; build `hello_world` per `esp32s2` con tempi | PASS | `ESP-IDF v6.1`; `esptool v5.7.0`; `Project build complete`, 39 s (completa) e 1 s (incrementale); dettagli in [toolchain](../firmware/toolchain.md). Nota: build `linux` non verificata, manca `libbsd-dev` |
| T2 | 2026-12-03 | `idf.ps1 -Project firmware/bringup set-target esp32s2` e `build`; `size`; controllo warning (rebuild dei nostri sorgenti) | PASS | `bringup.bin binary size 0x28150 bytes. Smallest app partition is 0x1e0000 bytes. 0x1b7eb0 bytes (92%) free.`; set-target 83 s, build 80 s, incrementale 9 s; 0 warning in `board`/`main`; partizioni accettate da IDF; ESP-IDF portato a v6.1.1 prima della build (`ESP-IDF v6.1.1`). Dettagli in [build e flash](../firmware/build-e-flash.md) |
| T3 | 2026-12-03 | (1) `flash.ps1 -Project firmware/bringup` dal firmware di fabbrica, senza pulsanti; (2) RST dell'utente, `ping`/`pippo`; (3) secondo flash dall'app con `flash.ps1` (`-After hard-reset`); (4) `python -P tools/hil/reopen_test.py` (5 cicli di apertura) sul firmware finale; (5) prova di conferma: apertura con RTS alto | PASS | (1) download mode automatica COM56 `303A:80C2` → COM57 `303A:0002`, hash verificati; `watchdog-reset` → codice 43. (2) COM58: `ping` → `OK`, `pippo` → `ERR 1 unknown_command`. (3) senza pulsanti: `APP_ATTIVA=True CODICE43=False`. (4) `ciclo 1..5 ping -> 'OK' PASS`, `ciclo 3 pippo -> 'ERR 1 unknown_command' PASS`, `RISULTATO: PASS` (firmware diagnostico: `boot per ciclo: [16, 16, 16, 16, 16] costante`). (5) apertura con DTR=1 e RTS=1, un `ping` → `OK`, chiusura: la board non risponde più (download mode), recuperata con `esptool --after hard-reset chip-id`. Bug iniziale "console muta alla seconda apertura": causa lato host (RTS alto → riavvio in download mode), non il firmware; vedi [console muta](../troubleshooting/console-muta-riavvio-da-rts.md). Banner perso se nessun terminale è aperto. Default `-After hard-reset`; PID 0002 condiviso fra ROM e app: [USB e download mode](../hardware/usb-e-download-mode.md) |
