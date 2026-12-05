# Specifiche (spec-driven development)

Ogni step del progetto ha una cartella `NNN-nome/` con tre documenti, scritti e approvati in quest'ordine:

1. `requirements.md` — cosa si vuole ottenere; requisiti numerati (`REQ-NNN-xx`) con criteri di accettazione verificabili.
2. `design.md` — come lo si realizza: decisioni, struttura del codice, pin, interfacce.
3. `tasks.md` — task piccoli e ordinati; ognuno indica i requisiti che copre e il test che lo chiude.

Un task è chiuso solo quando il suo test è passato e l'esito è registrato in `kb/tests/` e in `kb/log.md`.

## Stato

| Spec | Oggetto | Requisiti | Design | Task | Stato |
| :--- | :--- | :---: | :---: | :---: | :--- |
| [000-ambiente-e-board](000-ambiente-e-board/requirements.md) | Toolchain ESP-IDF, firmware base su S2 mini, CLI seriale, bus I2C | ✅ | ✅ | ✅ | **Completata** (2026-12-03): T1–T8 PASS, [esiti](../kb/tests/000-ambiente-e-board.md) |
| [001-bring-up-scd41](001-bring-up-scd41/requirements.md) | Qualifica completa del sensore SCD41 (Step 0 della spec originale) | ✅ | ✅ | ✅ | **Completata** (2026-12-03): **GO**; T1–T3, T5, T6 PASS, T4 rinunciato, [esiti](../kb/tests/001-bring-up-scd41.md) |
| [002-nodo-base](002-nodo-base/requirements.md) | Firmware di produzione senza MQTT: configurazione NVS e provisioning USB, Wi-Fi, misura e media, resilienza, log, pulsante e LED | ✅ | ✅ | ✅ | **Completata** (2026-12-05): T1–T7 PASS, T8 rinunciato (stabilità nel soak di 24 h della 003), [esiti](../kb/tests/002-nodo-base.md) |
| [003-mqtt](003-mqtt/requirements.md) | MQTT (telemetria, stato/LWT, `set`, `cmd/*`), OTA con rollback, discovery di Home Assistant: completa la v1 | ✅ | ✅ | ✅ | **Approvata** (2026-12-05), in corso: T1 PASS, T2 (prova sulla board) in corso, [esiti](../kb/tests/003-mqtt.md) |

Fonte di partenza: [kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md](../kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md).

Funzionalità rimandate alle versioni future: [backlog.md](backlog.md).
