# 001 — Bring-up del sensore SCD41: task

**Stato:** completata (2026-12-03), esito **GO**: [esiti](../../kb/tests/001-bring-up-scd41.md). Design: [design.md](design.md). Prerequisito: spec 000 completata.

| # | Task | Requisiti | Agente | Test che chiude il task | Documentazione KB | Serve l'utente? |
| :-: | :--- | :--- | :--- | :--- | :--- | :---: |
| T1 | Libreria `scd41` (API del design) sopra il driver Sensirion v1.2.0 + HAL su `i2c_bus` con statistiche; test sul PC con HAL finto: CRC (`0xBEEF` → `0x92`), conversioni, controllo dello stato idle/misura, sequenza FRC. | 02, 20 | Sonnet | Test sul PC verdi; build del bring-up senza errori. | `scd41/libreria-scd41.md` (API) | — |
| T2 | Comandi CLI `scd` (tabella del design), con `--confirm` e blocco di `persist`. | 04–08, 11–17, 19 | Sonnet | Sulla board: `scd serial` restituisce un seriale valido; `scd stats` conta le transazioni. | `firmware/cli-protocollo.md` (sezione scd) | — |
| T3 | `hil_001.py` fasi A, B, C. | 01, 02, 04–08, 11–14, 19 | Sonnet | Fasi eseguite, report salvato, tutti `PASS`. | `kb/tests/001-hil-report-<data>.md` | **Sì:** prova del respiro |
| T4 | `hil_001.py` fase D (30 min). | 03 | Haiku | 0 errori I2C/CRC, nessun brown-out. Se fallisce: piano B. | report + `hardware/alimentazione.md` | — |
| T5 | `hil_001.py` fase E (EEPROM, FRC, Q-13, factory reset). | 15, 16, 17 | Sonnet | Persistenza verificata; FRC ≠ `0xFFFF`; Q-13 risolta; sensore in stato di fabbrica. | report + `domande-aperte.md` (Q-13) | **Sì:** power cycle, aria esterna |
| T6 | Go / No-Go, lint della KB, push. | 18 | Haiku | Decisione registrata in `kb/tests/` e `kb/log.md`. | `kb/log.md` | — |
