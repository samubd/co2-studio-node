---
titolo: Firmware — API REST
tag: [firmware, api, rest]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.5, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — API REST

> **Rimandata alla v2** ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)). Pagina conservata come riferimento.

La [Web UI](web-ui.md) comunica con il firmware tramite API REST JSON.

| Endpoint | Uso (dedotto dalla specifica) |
| :--- | :--- |
| `/api/status` | stato e diagnostica (Dashboard) |
| `/api/config` | configurazione di rete, MQTT, sensore |
| `/api/sensor/frc` | wizard di [Forced Recalibration](../scd41/forced-recalibration.md) |
| `/api/logs` | [log di sistema](logging.md) |
| `/api/ota` | aggiornamento firmware ([sicurezza](sicurezza.md)) |

La specifica elenca solo i percorsi: metodi HTTP, parametri e formato delle risposte non sono definiti.
L'unico metodo citato è `GET /api/config`.

## Vincolo sulle password

Le password Wi-Fi e MQTT **non vengono mai restituite in chiaro** da `GET /api/config`. Vedi
[sicurezza](sicurezza.md).

## Vedi anche

- [Web UI](web-ui.md)
- [Sicurezza](sicurezza.md)
- [Logging](logging.md)
