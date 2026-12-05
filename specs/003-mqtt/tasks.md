# 003 — MQTT, OTA e Home Assistant: task

**Stato:** bozza (2026-12-03, rivista il 2026-12-05), da approvare. Design: [design.md](design.md). Prerequisito: spec 002 completata.

Stesso modo di lavoro della spec 002: approvazione unica, task di fila, un commit per task, push a fine spec.

| # | Task | Requisiti | Agente | Test che chiude il task | Documentazione KB | Serve l'utente? |
| :-: | :--- | :--- | :--- | :--- | :--- | :---: |
| T1 | Logica pura di `mqttnode` (topic, `set`, JSON) con test sul PC. | 03–05, 10 | Sonnet | Test sul PC rossi → verdi. | `firmware/mqtt-configurazione.md` | — |
| T2 | Client, LWT, telemetria, `set`, `config`, `cmd/*` (OTA esclusa), discovery, pulizia. | 01–08, 10, 11 | Sonnet | Build; prova manuale col broker (`status`, `telemetry`). | `firmware/mqtt-telemetria.md`, `firmware/mqtt-comandi.md`, `firmware/home-assistant-discovery.md` | — |
| T3 | OTA con rollback. | 09 | Sonnet | OTA riuscita e rollback provato sulla board. | `firmware/sicurezza.md`, `firmware/ota.md` | Forse (~1 min: consenso del firewall di Windows a `python -m http.server`) |
| T4 | `hil_003.py` (in parallelo a T2/T3) e fase A, con un solo factory reset e una sola FRC del sensore (design, Test). | 01–11 | Sonnet | Report `kb/tests/003-hil-report-<data>.md`, tutti PASS. | `firmware/test-hil-003.md` | — |
| T5 | Fase B con l'utente: `offline` allo scollegamento, entità in Home Assistant. | 02, 10 | — | PASS nel report. | report | **Sì** (~5 min) |
| T6 | Fase C (24 h), chiusura della v1, lint, push. | 12 | Haiku | Telemetria senza buchi, nessun riavvio. | `kb/tests/003-mqtt.md`, `kb/log.md` | — |
