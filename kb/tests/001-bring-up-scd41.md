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
