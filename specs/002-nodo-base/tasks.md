# 002 — Nodo base: task

**Stato:** completata (2026-12-05): T1–T7 PASS, T8 rinunciato (soak senza controllo finale, stabilità rimandata al soak di 24 h della spec 003); [esiti](../../kb/tests/002-nodo-base.md).
Approvata il 2026-12-03. Design: [design.md](design.md). Prerequisito: spec 001 completata (GO).

Modo di lavoro (per andare più veloci): approvazione una volta per la spec; i task si eseguono di fila senza
fermarsi, un commit per task, push a fine spec. L'utente serve solo in T7. Le build C restano in sequenza (stessa
cartella di build in WSL e poca RAM sul PC); gli script Python vanno in parallelo.

| # | Task | Requisiti | Agente | Test che chiude il task | Documentazione KB | Serve l'utente? |
| :-: | :--- | :--- | :--- | :--- | :--- | :---: |
| T1 | Componente `config` (schema, NVS, CLI) + `evlog`. | 01, 12 | Sonnet | Test sul PC rossi → verdi; build di `node` (scheletro) OK. | `firmware/configurazione-nvs.md`, `firmware/logging.md` | — |
| T2 | `tools/provision.py` + `config.example.toml` (in parallelo a T1). | 02 | Haiku | Prova a secco (`--dry-run`) sui comandi generati; `config.toml` non tracciato. | `firmware/provisioning-usb.md` | — |
| T3 | Componente `measure` (task, media, coda comandi, FRC, recupero I2C, TWDT, debug). | 06–11 | Sonnet | Test sul PC (media, scarti, FRC in coda); build OK. | `firmware/misura.md`, `firmware/resilienza.md` | — |
| T4 | `netmgr` (Wi-Fi, backoff, IP statico, mDNS) + `ui` (pulsante, LED) + `main` (stati, `status`). | 03–05, 13, 14 | Sonnet | Test sul PC (backoff, pulsante, LED); build e flash; `status` sulla board. | `firmware/macchina-a-stati.md`, `firmware/wifi-e-provisioning.md` | — |
| T5 | `hil_002.py` fasi A, B, C (in parallelo a T3/T4). | tutti | Sonnet | Script pronto; controllo degli argomenti senza board. | `firmware/test-hil-002.md` | — |
| T6 | Fase A sulla board (provisioning reale, stati, mDNS, media, a caldo, FRC ≈ 0, recupero I2C, watchdog, backoff). | 01–12 | Sonnet | Report `kb/tests/002-hil-report-<data>.md`, tutti PASS. | report | — |
| T7 | Fase B con l'utente (pulsante 2/7/17 s, LED, sensore scollegato facoltativo). | 10, 13, 14 | — | PASS registrati nel report. | report | **Sì** (~5 min) |
| T8 | Fase C (soak 2 h), chiusura della spec, lint, push. | 15 | Haiku | `status` a fine soak: nessun riavvio, 0 errori non recuperati, heap stabile. | `kb/tests/002-nodo-base.md`, `kb/log.md` | — |
