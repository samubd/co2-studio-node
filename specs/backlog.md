# Backlog — versioni future

Funzionalità decise fuori dalla v1. Ogni voce diventa una spec `NNN-nome/` quando la si pianifica.

| ID | Elemento | Origine | Note |
| :--- | :--- | :--- | :--- |
| B-01 | **Single shot** e **single shot RHT-only** nella libreria `scd41` (API, CLI, test ex REQ-001-09/10) | Q-03, [ADR-0004](../kb/decisions/0004-telemetria-media-qos0.md) | Il primo single shot dopo un power cycle va scartato; in single shot l'ASC si comporta diversamente ([modalità di misura](../kb/scd41/modalita-di-misura.md)). |
| B-02 | **Web UI** di management e **API REST** | [ADR-0003](../kb/decisions/0003-configurazione-v1-senza-web-ui.md) | Riferimento: [web-ui](../kb/firmware/web-ui.md), [api-rest](../kb/firmware/api-rest.md). |
| B-03 | **SoftAP + captive portal** per il provisioning senza USB | [ADR-0003](../kb/decisions/0003-configurazione-v1-senza-web-ui.md) | Riferimento: [Wi-Fi e provisioning](../kb/firmware/wifi-e-provisioning.md). |
| B-04 | **Cifratura** di NVS / flash encryption per le credenziali | [ADR-0003](../kb/decisions/0003-configurazione-v1-senza-web-ui.md) (limite noto) | Valutare l'impatto su OTA e flash via USB. |
| B-05 | **TLS verso il broker MQTT** (e OTA solo HTTPS) con verifica del certificato | [ADR-0003](../kb/decisions/0003-configurazione-v1-senza-web-ui.md), spec 003 "Fuori ambito" | Oggi canale in chiaro: vedi i limiti noti in [sicurezza](../kb/firmware/sicurezza.md). Valutare memoria (mbedTLS su S2) e gestione della CA. |
