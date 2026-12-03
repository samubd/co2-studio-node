# 001 — Bring-up del sensore SCD41: task

**Stato:** in attesa di approvazione. Design: [design.md](design.md). Prerequisito: spec 000 completata.

| # | Task | Requisiti | Agente | Test che chiude il task | Documentazione KB | Serve l'utente? |
| :-: | :--- | :--- | :--- | :--- | :--- | :---: |
| T1 | Componente `scd4x`: driver Sensirion v1.2.0 + HAL su `i2c_bus` con statistiche; test sul PC del calcolo CRC (vettore `0xBEEF` → `0x92`) e delle conversioni. | 02 | Sonnet | Test sul PC verdi; build del bring-up senza errori. | `scd41/driver-c.md` | — |
| T2 | Comandi CLI `scd` (tabella del design), con `--confirm` e blocco di `persist`. | 04–17 | Sonnet | Sulla board: `scd serial` restituisce un seriale valido; `scd stats` conta le transazioni. | `firmware/cli-protocollo.md` (sezione scd) | — |
| T3 | `hil_001.py` fasi A, B, C. | 01, 02, 04–14 | Sonnet | Fasi eseguite, report salvato, tutti `PASS`. | `kb/tests/001-hil-report-<data>.md` | **Sì:** prova del respiro |
| T4 | `hil_001.py` fase D (30 min). | 03 | Haiku | 0 errori I2C/CRC, nessun brown-out. Se fallisce: piano B. | report + `hardware/alimentazione.md` | — |
| T5 | `hil_001.py` fase E (EEPROM, FRC, Q-13, factory reset). | 15, 16, 17 | Sonnet | Persistenza verificata; FRC ≠ `0xFFFF`; Q-13 risolta; sensore in stato di fabbrica. | report + `domande-aperte.md` (Q-13) | **Sì:** power cycle, aria esterna |
| T6 | Go / No-Go, lint della KB, push. | 18 | Haiku | Decisione registrata in `kb/tests/` e `kb/log.md`. | `kb/log.md` | — |
