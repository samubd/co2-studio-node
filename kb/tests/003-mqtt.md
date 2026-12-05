---
titolo: Esiti dei test — spec 003 (MQTT, OTA, Home Assistant)
tag: [test, spec-003, mqtt]
fonti: [../firmware/mqtt-configurazione.md, ../firmware/test-unitari.md, ../../specs/003-mqtt/tasks.md]
aggiornato: 2026-12-05
stato: bozza
---

# Esiti dei test — spec 003

| Task | Data | Test | Esito | Evidenza |
| :--- | :--- | :--- | :--- | :--- |
| T1 | 2026-12-05 | (1) test host: `powershell -File tools/idf.ps1 -Project firmware/test_host --preview build` + `wsl -d Ubuntu -- bash -lc '~/build/test_host/test_host.elf'`, scritti prima `test_mqttnode.c` con funzioni che restituiscono errore (rosso), poi l'implementazione; (2) verifica della compilazione per la board: `mqttnode` aggiunto per prova ai `PRIV_REQUIRES` di `firmware/node/main`, `powershell -File tools/idf.ps1 -Project firmware/node build`, poi modifica annullata (la inclusione definitiva è di T2). Nessun accesso alla board né alla porta seriale | PASS | (1) rosso: `148 Tests 28 Failures 0 Ignored` (28 nuovi, i 120 esistenti verdi); verde: `148 Tests 0 Failures 0 Ignored` / `OK`, 0 `warning:` nei sorgenti di `mqttnode`. (2) `Project build complete`, `node.bin` 0xd34d0 byte (56 % libero nella partizione OTA), cJSON 1.7.19 dal component manager. cJSON non è più nel core di IDF 6.1.1: `espressif/cjson` in `idf_component.yml` di `mqttnode`. Dettagli: [MQTT configurazione](../firmware/mqtt-configurazione.md), [test unitari](../firmware/test-unitari.md) |
