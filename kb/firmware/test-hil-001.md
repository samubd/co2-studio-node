---
titolo: Test HIL spec 001 (hil_001.py)
tag: [test, hil, spec-001, scd41, python]
fonti: [../../tools/hil/hil_001.py, ../../specs/001-bring-up-scd41/design.md, ../../specs/001-bring-up-scd41/requirements.md, cli-comandi-scd.md, ../troubleshooting/console-muta-riavvio-da-rts.md]
aggiornato: 2026-12-03
stato: bozza
---

# Test HIL spec 001 — `hil_001.py`

Script a **fasi** per il bring-up dell'SCD41 (T3, T4, T5). Come [hil_000](test-hil.md): porta aperta solo con
`tools/hil/serial_console.py` (DTR=1, RTS=0 prima di `open()`), `python -P`, controllo preliminare con `ping`
(board muta: messaggio con il recupero `esptool`, exit 2, nessun report). Comandi dei test: [comandi scd](cli-comandi-scd.md).

```powershell
python -P tools/hil/hil_001.py [--phases A,B,C] [--interactive] [--soak-min 30] [--port COM58] [--report PATH | --no-report] [--csv PATH] [--csv-e PATH] [--confirm-eeprom]
```

| Opzione | Effetto |
| :--- | :--- |
| `--phases` | Fasi da eseguire (default `A,B,C`). `D` = soak di alimentazione. `E` = EEPROM/FRC: solo da sola, con `--interactive` e `--confirm-eeprom`, altrimenti exit 2 prima di aprire la porta |
| `--interactive` | Abilita la prova del respiro (REQ-001-07); senza, resta `MANUAL` |
| `--soak-min N` | Durata della fase D (default 30 minuti) |
| `--report PATH`, `--no-report` | Report (default `kb/tests/001-hil-report-<data>.md`) |
| `--csv PATH` | CSV della fase D (default `kb/tests/data/001-fase-d-<data>.csv`; con `--no-report` nessun CSV) |
| `--csv-e PATH` | CSV della fase E (default `kb/tests/data/001-fase-e-<data>.csv`; con `--no-report` nessun CSV) |
| `--confirm-eeprom` | Obbligatorio per la fase E (scrive la EEPROM del sensore) |

Exit 0 se nessun `FAIL` (i `MANUAL` non contano), 1 se ci sono `FAIL`, 2 se la board non risponde o si chiede E.
`scd persist --confirm`, `scd frc`, `scd factory-reset --confirm` li invia **solo la fase E**, una volta ciascuno; le fasi A-D scrivono solo nella RAM del sensore.

## Sensore e fine fase

A inizio script: `scd stop` (se in power down, prima `wakeup`), statistiche iniziali annotate, lettura del seriale.
A fine di ogni fase e in caso di eccezione: `scd stop` best effort; il sensore resta in idle.

## Fasi e controlli

| Fase | Requisiti | Controlli |
| :--- | :--- | :--- |
| A base (~2 min) | 01, 02, 04, 05 | `i2c freq` 100000 e 400000 + `i2c scan` trovano `0x62` (altri indirizzi: INFO), ripristino 100 kHz; `stats reset`, 50 x `scd serial` uguali e validi, `scd stats` con `crc_errors=0 nack=0 timeout=0 transactions>=50`; `scd variant` (INFO); `scd selftest` = `0x0000` |
| B misure (~4 min, +3 min col respiro) | 06, 07, 08 | periodic: `watch 11` (prima `discarded=1`, 10 valide), cadenza, plausibilita', stabilita'; INFO `scd read` senza dato pronto (atteso `ERR 11 nack`, voluto) e `stats reset`; respiro; low power: `watch 6`, cadenza, plausibilita', media coerente con periodic |
| C configurazione (~1 min) | 11, 12, 13, 14, 19 | valori iniziali (INFO), set/get in RAM, supporto ASC target (`ERR 15` = non supportato, PASS entrambi), pressione durante la misura, power down / wake up, `reinit` e ritorno ai valori iniziali; `scd stats` finale (NACK attesi = numero di `ERR 15`) |
| D alimentazione (`--soak-min` min) | 03 | `info` iniziale, `stats reset`, `start periodic`, `watch 12` ripetuto; CSV `t_s,co2_ppm,temp_c,rh_pct`; nessun errore, letture >= 95% delle attese, `scd state` = periodic, `stats` a zero, `reset_reason` uguale all'iniziale e != `brownout` |

## Soglie (costanti in testa allo script)

| Costante | Valore | Uso |
| :--- | :--- | :--- |
| cadenza periodic / low power | 4,5...5,5 s / 28...32 s | differenza di `t_ms` fra letture consecutive |
| plausibilita' | CO2 400...5000 ppm, T -10...60 C, RH 0...100 % | tutte le letture valide |
| stabilita' (periodic) | salto <= 150 ppm, max-min <= 250 ppm | 10 letture |
| coerenza low power | `\|media lp - media periodic\| <= 100 ppm + 10%` | |
| respiro | picco > 1500 ppm **e** picco >= baseline + 300 ppm; RH picco > baseline + 2 %; ultima lettura <= baseline + 50% dell'escursione | la stanza e' gia' ~1600 ppm: la soglia assoluta da sola non basta |
| soak | letture >= 95% di `elapsed/5` | fase D |

Timeout dei comandi: self test 25 s; `watch n` periodic `5n + 35` s, low power `30n + 100` s.

## Fase E — EEPROM e calibrazione (REQ-001-15, 16, 17, Q-13)

```powershell
python -P tools/hil/hil_001.py --phases E --interactive --confirm-eeprom
```

Durata ~13 min. **Utente**: stare lontano dal sensore (niente respiro) per tutta la fase e, al messaggio
`>>> SCOLLEGA il cavo USB ... <<<`, scollegare il cavo USB, attendere 10 s e ricollegarlo (attesa max 10 min per passaggio).

| Passo | Cosa fa | Controllo |
| :--- | :--- | :--- |
| 1 | `info`, `to_idle`, lettura PARAMS (INFO, valori di fabbrica attesi: temp_offset 4.00, altitude 0, ASC 1/44/156/400), `stats reset` | solo INFO |
| 2 REQ-15 | `set altitude 100`, `persist --confirm` (una sola volta), `reinit` | altitude = 100 letto dalla EEPROM |
| 3 M0 | `start periodic`, `watch 48` (scarta `discarded=1`); M0 = media ultime 12 | misura >= 180 s prima della FRC. `DELTA` = -200 se `round(M0)-200 >= 400`, altrimenti +200; target = `round(M0)+DELTA` in 400..2000 (se limitato a 2000, DELTA = target - M0) |
| 4 FRC | `stop`, `frc <target>` | OK e `correction_ppm` presente (!= 0xFFFF) |
| 5 M1 | `start periodic`, `watch 25` | `abs((M1-M0) - DELTA) <= 100` |
| 6 power cycle | chiude la porta, attende sparizione e ricomparsa (3 s di pausa), ping | `reset_reason == poweron`; altitude = 100 dopo il power cycle |
| 7 M2 | `stats reset`, `watch 25` | - |
| 8 Q-13 | `classify_q13(M0, M1, M2, DELTA)` | `persistente` (`\|M2-M1\| < \|DELTA\|/2` e < `\|M2-M0\|`) o `volatile` (simmetrico): PASS; `non conclusivo`: FAIL |
| 9 REQ-17 | `stop`, `factory-reset --confirm` | OK; PARAMS di fabbrica (tolleranza 0,01) |
| 10 M3 | `watch 25` (sola lettura) | `abs(M3-M0) < abs(DELTA)/2` (FRC cancellata) |
| 11 REQ-16 | `scd stats` prima e dopo il power cycle | `nack=0 timeout=0 crc_errors=0` |

Il factory reset (passi 9-10) e' tentato **sempre** se il persist e' stato inviato e la porta c'e' (`try/finally`), anche se
passi precedenti falliscono; se la porta non c'e' lo script lo dice e va fatto a mano. Le letture M0..M3 vanno nel CSV
`passo,t_s,co2_ppm,temp_c,rh_pct`, scritto con flush dopo ogni `watch`. Timeout: persist, factory reset, frc, stop/start 5 s;
`watch n` `5n + 60` s. La logica pura (`classify_q13`, `calc_delta_target`) e' provata offline, senza board.

## Report

`kb/tests/001-hil-report-<AAAA-MM-GG>.md`: in testa firmware, seriale e data/ora di ogni fase; riepilogo; una sezione
`## Fase X` per fase con tabella requisito / esito / evidenza e log. Se il file esiste, **si sostituiscono solo le sezioni
delle fasi eseguite**. Esiti per task: [spec 001](../tests/001-bring-up-scd41.md).
