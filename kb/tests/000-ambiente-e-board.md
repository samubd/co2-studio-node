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
