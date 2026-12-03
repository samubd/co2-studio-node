---
titolo: Test HIL su hardware (hil_000.py)
tag: [test, hil, spec-000, python]
fonti: [../../tools/hil/hil_000.py, ../../specs/000-ambiente-e-board/design.md, ../tests/000-ambiente-e-board.md, ../troubleshooting/console-muta-riavvio-da-rts.md]
aggiornato: 2026-12-03
stato: bozza
---

# Test HIL (hardware in the loop)

`tools/hil/hil_000.py` esegue con un solo comando i controlli di REQ-000-04...09 (e `reboot`) sulla board
collegata (CLI su USB CDC, SCD41 cablato) e scrive un report con l'esito per requisito (REQ-000-11).

```powershell
python -P tools/hil/hil_000.py [--port COM58] [--interactive] [--button-window 30]
```

Usare sempre `python -P` (mai `-I`). La porta si apre solo con `tools/hil/serial_console.py`
(DTR=1, RTS=0 prima di `open()`), altrimenti la board va in download mode:
vedi [console muta](../troubleshooting/console-muta-riavvio-da-rts.md).

## Opzioni

| Opzione | Effetto |
| :--- | :--- |
| `--port COMx` | Porta da usare; senza, la cerca per VID `303A` |
| `--interactive` | LED e pulsante chiedono conferma all'utente con `input()` |
| `--button-window N` | LED fisso come segnale, `button` letto ogni ~0,2 s per N secondi; REQ-08 `PASS` se si vede almeno un ciclo released, pressed, released |
| `--button-presses N` | Con `--button-window`: la finestra si chiude in anticipo dopo N cicli completi (default 2) |
| `--report PATH` | Scrive il report in `PATH` |
| `--no-report` | Non scrive il report |
| `--scans N`, `--cycles N` | Numero di `i2c scan` (20) e di cicli di riapertura (5) |

## Riscontro visivo nella finestra del pulsante

Messaggio: "LED fisso: premi BOOT N volte; il LED si spegne mentre tieni premuto". Quando `button` passa a
`pressed` lo script manda `led off`; quando torna `released` manda `led on`. Finita la finestra il LED
torna a `led blink 500`.

## Controllo preliminare

Appena aperta la porta, fino a 3 `ping`. Se nessuno risponde `OK`: messaggio
`ERRORE: la board non risponde a ping (forse in download mode: recupera con 'python -m esptool --chip esp32s2 -p <porta> --after hard-reset chip-id')`,
exit code **2**, nessun altro test e **nessun report**. Vale anche se la porta non si apre
(prova senza toccare la board: `--port COM3`, porta Bluetooth).

## Porta persa

Se pyserial solleva `SerialException` o `OSError` durante un test (USB sparita, RST premuto), quel test
diventa `FAIL` con evidenza "porta persa: <errore>", senza traceback. Lo script cerca la porta per VID `303A`
per circa 10 s, la riapre con `open_console()` e prosegue con i test successivi. Se non la ritrova, salta i
test rimanenti (risultano `FAIL`, "nessun controllo eseguito"), stampa il riepilogo e scrive il report.

## Esiti

- `PASS` / `FAIL`: controllato dallo script. `MANUAL`: i comandi rispondono OK, ma serve una persona.
- REQ-07 senza `--interactive` e REQ-08 senza `--button-window` o `--interactive` valgono `MANUAL`
  (REQ-08 a condizione che a riposo `button` legga `released`).
- Exit code 0 se non ci sono `FAIL` (i `MANUAL` non contano), 1 se ci sono `FAIL`, 2 se la board non
  risponde al controllo preliminare.
- A fine prova il LED torna a `led blink 500`.

## Report

Default: `kb/tests/000-hil-report-<AAAA-MM-GG>.md` (frontmatter KB, tabella requisito, firmware, data, porta,
estratto del log e sezione finale "Conferme dell'utente", da compilare a mano). Il comando `reboot` e'
verificato con una riga a parte: la porta torna, `ping` risponde, `reset_reason=sw`.

Esiti per task: [test spec 000](../tests/000-ambiente-e-board.md).

Per la spec 001 (SCD41, fasi A-D): [test HIL spec 001](test-hil-001.md) (`tools/hil/hil_001.py`).
