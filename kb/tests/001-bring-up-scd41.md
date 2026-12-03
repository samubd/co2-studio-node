---
titolo: Esiti dei test — spec 001 (bring-up SCD41)
tag: [test, spec-001, scd41]
fonti: [../specs/001-bring-up-scd41/tasks.md, scd41/libreria-scd41.md, firmware/test-unitari.md]
aggiornato: 2026-12-03
stato: bozza
---

# Esiti dei test — spec 001

| Task | Data | Test | Esito | Evidenza |
| :--- | :--- | :--- | :--- | :--- |
| T1 | 2026-12-03 | (1) test host: `powershell -File tools/idf.ps1 -Project firmware/test_host --preview build` + `wsl -d Ubuntu -- bash -lc '~/build/test_host/test_host.elf'`, prima con funzioni vuote della libreria (rosso), poi con l'implementazione; (2) `powershell -File tools/idf.ps1 -Project firmware/bringup build` (libreria collegata, nessun comando); la board non è stata usata | PASS | (1) rosso: `45 Tests 14 Failures 0 Ignored` (i 14 nuovi in `test_scd41.c`; i 31 della spec 000 verdi); verde: `45 Tests 0 Failures 0 Ignored` / `OK`, exit 0. Coperti: CRC `0xBEEF` -> `0x92`, conversioni, stato idle/misura, sequenza FRC (`0xFFFF` = errore), prima lettura scartata, ASC target NACK -> `ESP_ERR_NOT_SUPPORTED`, statistiche. (2) `Project build complete`, 0 `warning:` nei nostri sorgenti (`scd41`, `main`; rebuild forzato), `bringup.bin` 197504 byte. Driver Sensirion `embedded-i2c-scd4x` 1.2.0 (`d953712`), file non modificati. Dettagli: [libreria scd41](../scd41/libreria-scd41.md). **Non verificato sul sensore:** HAL su `i2c_bus` e tempi reali (T2/T3) |
| T2 | 2026-12-03 | (1) test host come T1: scritti prima i 12 test di `test_scd41_cli.c` con funzioni vuote (rosso), poi l'implementazione; (2) `powershell -File tools/idf.ps1 -Project firmware/bringup build`; sulla board: `tools/hil/t2_check.py` (non lanciato dall'agente) | PASS | (1) rosso: `57 Tests 11 Failures 0 Ignored`; verde: `57 Tests 0 Failures 0 Ignored` / `OK` (i 45 precedenti restano verdi). (2) `Project build complete`, 0 `warning:` nei nostri sorgenti, `bringup.bin` 0x334d0 byte (89% libero). Comandi, errori 11-15, formato di `watch` e stack CLI 6144: [comandi scd](../firmware/cli-comandi-scd.md). (3) board (flash con `tools/flash.ps1`, poi `python -P tools/hil/t2_check.py`): `RISULTATO: PASS (24/24)`; `serial=0x98ab79073bde` (3 letture uguali), `variant=0x1441`; `scd stats` da 1 a 9 transazioni con `nack=0 timeout=0 crc_errors=0`; `watch 2` in periodic: `t_ms=4624 co2_ppm=1605 temp_c=14.85 rh_pct=51.61 discarded=1`, `t_ms=9254 co2_ppm=1595 temp_c=14.86 rh_pct=52.54 discarded=0`; `selftest` in misura → `ERR 14 not_idle`; sensore lasciato in idle. T bassa: offset di temperatura di fabbrica (da leggere in T3) |
