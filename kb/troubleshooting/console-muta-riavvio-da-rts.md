---
titolo: Console USB CDC muta dalla seconda apertura (riavvio causato da RTS)
tag: [troubleshooting, usb, console, rts, dtr, hil]
fonti: [../tests/000-ambiente-e-board.md, https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_usb_cdc_rom_console/usb_console.c, ../../tools/hil/serial_console.py, ../../tools/hil/reopen_test.py]
aggiornato: 2026-12-03
stato: verificato
---

# Console USB CDC muta dalla seconda apertura

## Sintomo

Con il firmware `bringup` la prima apertura della porta risponde (`ping` → `OK`); dalla seconda nessun byte,
nemmeno gli heartbeat. La porta COM resta presente con `303A:0002`; `esptool --before no-reset` dà "No serial data
received". Sembra che l'app sia bloccata, ma **non lo è**.

## Causa (confermata)

Lato **host**. La console USB CDC di IDF interpreta DTR/RTS come l'auto-reset di esptool
(`esp_usb_cdc_rom_console/usb_console.c`, funzione `esp_usb_console_cdc_acm_cb`): su un **fronte di discesa di
RTS**, con DTR=1 accoda il riavvio in download mode, con DTR=0 un riavvio normale; parte dopo circa 50 ms.
pyserial su Windows apre la porta con RTS alto; impostare `rts=False` dopo `open()` crea il fronte e la board riparte
in **download mode** (ROM: non risponde a `ping`; PID `303A:0002` uguale a quello dell'app, vedi
[USB e download mode](../hardware/usb-e-download-mode.md)). Anche **chiudere** la porta con RTS alto lo provoca.

Prove (2026-12-03, firmware diagnostico poi rimosso):
- apertura con DTR=1/RTS=0 impostati **prima** di `open()`: 9 cicli su 9 `OK`, `boot` e `t` continui, `printf` mai bloccata;
- apertura con RTS alto, un `ping` (risponde `OK`), chiusura: la board non risponde più e non manda hb; `boot` resta
  16 finché `esptool --after hard-reset chip-id` la riavvia (diventa 17): era in download mode, non in boot loop;
- `clearerr(stdin)` non ha cambiato nulla.

## Correzione

`tools/hil/serial_console.py`: `open_console()` imposta `dtr=True`, `rts=False` **prima** di `open()`, attende
0,5 s e svuota il buffer. **Regola: RTS non deve mai essere alto.** Vale per ogni script che apre la porta.
Terminali e monitor che alzano RTS possono riavviare la board: `idf.py monitor` non è stato verificato (da fare).
Recupero senza pulsanti: `python -m esptool --chip esp32s2 -p <porta> --after hard-reset chip-id`.

## Verifica

`python -P tools/hil/reopen_test.py` (5 cicli open → `ping` → `OK` → close, `pippo` → `ERR 1 unknown_command` nel
ciclo 3): PASS 5/5 sia col firmware diagnostico (`boot` costante) sia col firmware finale.

## Note per T4 e per gli script

- `fgetc(stdin)` sulla console USB CDC non è bloccante: restituisce `EOF` quando non ci sono dati (~100/s con il
  `vTaskDelay(10)` del bring-up). **Risolto in T4:** la CLI usa `read()` con stdin reso bloccante via `fcntl`
  ([CLI, protocollo](../firmware/cli-protocollo.md)).
- Nei primi istanti dopo l'apertura alcuni byte si perdono (righe `# hb` troncate) e il banner di avvio non arriva
  se nessuno ha la porta aperta: i test non devono contarci; da qui il `settle` + `reset_input_buffer()`.
- Il firmware di produzione dovrebbe restare tollerante alla riconnessione dell'host.
