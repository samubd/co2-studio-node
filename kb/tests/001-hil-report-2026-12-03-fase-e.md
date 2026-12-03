---
titolo: Report HIL spec 001 del 2026-12-03 — fase E
tag: [test, spec-001, hil, scd41]
fonti: [../../tools/hil/hil_001.py, ../../specs/001-bring-up-scd41/requirements.md, ../firmware/test-hil-001.md]
aggiornato: 2026-12-03
stato: verificato
---

# Report HIL spec 001 — 2026-12-03, fase E

Script: `tools/hil/hil_001.py`; descrizione, soglie e opzioni: [test HIL spec 001](../firmware/test-hil-001.md).
Ogni sezione contiene solo l'ultima esecuzione della fase. Fasi A, B, C: [report principale](001-hil-report-2026-12-03.md).

- Fase E: 2026-12-03 14:39; firmware 0.0.1-bringup; seriale sensore 0x98ab79073bde; comando `python -P tools/hil/hil_001.py --phases E --interactive --confirm-eeprom --report kb/tests/001-hil-report-2026-12-03-fase-e.md`.

## Riepilogo

| Requisito | Fase | Esito |
| :--- | :---: | :---: |
| REQ-001-15 | E | PASS |
| REQ-001-16 | E | PASS |
| Q-13 | E | PASS |
| REQ-001-17 | E | PASS |

## Fase E — EEPROM e calibrazione

- Eseguita: 2026-12-03 14:39; firmware 0.0.1-bringup; seriale sensore 0x98ab79073bde; comando `python -P tools/hil/hil_001.py --phases E --interactive --confirm-eeprom --report kb/tests/001-hil-report-2026-12-03-fase-e.md`.
- Valori iniziali (prima di ogni scrittura): `temp_offset`=4.00; `altitude`=0; `asc_enabled`=1; `asc_initial_period`=44; `asc_standard_period`=156; `asc_target`=400.
- Q-13 (FRC persistente senza persist?): **persistente** (M0 787.1, M1 616.3, M2 662.9, DELTA -200 -> persistente).
- Valori: M0=787.1, M1=616.3, M2=662.9, M3=836.4; DELTA=-200; target FRC=587; correction_ppm=-199; Q-13=persistente.
- Dati: `kb/tests/data/001-fase-e-2026-12-03.csv` (`passo,t_s,co2_ppm,temp_c,rh_pct`).

| Requisito | Esito | Evidenza |
| :--- | :---: | :--- |
| REQ-001-15 | PASS | altitude 100 scritta, persist OK, reinit: altitude=100 |
| REQ-001-16 | PASS | M0 787.1, FRC a 587 ppm (correction_ppm=-199), M1 616.3, DELTA -200; stats prima {'transactions': 2805, 'nack': 0, 'timeout': 0, 'crc_errors': 0}, dopo {'transactions': 957, 'nack': 0, 'timeout': 0, 'crc_errors': 0} |
| Q-13 | PASS | M0 787.1, M1 616.3, M2 662.9, DELTA -200 -> persistente |
| REQ-001-17 | PASS | dopo factory reset: temp_offset=4.00, altitude=0, asc_enabled=1, asc_initial_period=44, asc_standard_period=156, asc_target=400; M3 836.4 vs M0 787.1 |

```text
  M0=787.1 ppm, DELTA=-200, target FRC=587 ppm
[REQ-001-16] scd frc 587 -> OK e correction_ppm                   PASS  (['correction_ppm=-199'], 'OK')
[REQ-001-16] correction_ppm                                       INFO  -199
[REQ-001-16] scd start periodic (dopo FRC)                        PASS  ([], 'OK')
[REQ-001-16] M1: watch 25, 25 righe valide e OK                   PASS  (25, 'OK')
  M1: watch 25 in 117 s, 24 letture utili
  M1=616.3 ppm (max-min 6), M1-M0=-170.8, DELTA=-200
[REQ-001-16] la FRC sposta la misura di ~DELTA (|(M1-M0)-DELTA| <= 100) PASS  M0 787.1, M1 616.3, DELTA -200, target 587
  power cycle: in attesa che la porta sparisca (max 600 s)
  porta sparita dopo 17 s
  porta ricomparsa: COM58 dopo 13 s
  ping dopo il power cycle: OK
[REQ-001-15] reset_reason = poweron (vero power cycle)            PASS  poweron
[REQ-001-15] altitude = 100 persistito dopo il power cycle        PASS  ('100', 'OK')
[Q-13] scd start periodic (dopo power cycle)                PASS  ([], 'OK')
[Q-13] M2: watch 25, 25 righe valide e OK                   PASS  (25, 'OK')
  M2: watch 25 in 117 s, 24 letture utili
[Q-13] Q-13: la FRC dopo power cycle e' persistente         PASS  M0 787.1, M1 616.3, M2 662.9, DELTA -200 -> persistente
[REQ-001-17] scd factory-reset --confirm -> OK                    PASS  ([], 'OK')
[REQ-001-17] dopo il factory reset i PARAMS sono di fabbrica      PASS  {'temp_offset': '4.00', 'altitude': '0', 'asc_enabled': '1', 'asc_initial_period': '44', 'asc_standard_period': '156', 'asc_target': '400'}
[REQ-001-17] scd start periodic (dopo factory reset)              PASS  ([], 'OK')
[REQ-001-17] M3: watch 25, 25 righe valide e OK                   PASS  (25, 'OK')
  M3: watch 25 in 117 s, 24 letture utili
[REQ-001-17] correzione FRC cancellata (|M3-M0| < |DELTA|/2)      PASS  M0 787.1, M3 836.4, |d| 49.3, soglia 100
[REQ-001-16] scd stats prima del power cycle: nack=0 timeout=0 crc_errors=0 PASS  {'transactions': 2805, 'nack': 0, 'timeout': 0, 'crc_errors': 0}
[REQ-001-16] scd stats dopo il power cycle: nack=0 timeout=0 crc_errors=0 PASS  {'transactions': 957, 'nack': 0, 'timeout': 0, 'crc_errors': 0}
  valori: M0=787.1, M1=616.3, M2=662.9, M3=836.4; DELTA=-200; target FRC=587; correction_ppm=-199; Q-13=persistente
  Q-13        PASS    M0 787.1, M1 616.3, M2 662.9, DELTA -200 -> persistente
```
