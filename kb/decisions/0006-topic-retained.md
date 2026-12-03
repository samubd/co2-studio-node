---
titolo: ADR-0006 — Topic retained (status, discovery, config) e pulizia dei retained
tag: [decisione, firmware, mqtt]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0004-telemetria-media-qos0.md, decisions/0005-calibrazione-e-reset.md]
aggiornato: 2026-12-03
stato: bozza
---

# ADR-0006 — Topic retained

- **Stato della decisione:** accettata (utente, 2026-12-03). Chiude Q-14.
- **Modifica:** [ADR-0003](0003-configurazione-v1-senza-web-ui.md) §3, dove `<base_topic>/config` era indicato
  "retained, QoS 1".

## Decisione

| Topic | Retained | Motivo |
| :--- | :--- | :--- |
| `<base_topic>/telemetry` | no | già deciso in [ADR-0004](0004-telemetria-media-qos0.md) |
| `<base_topic>/status` | sì | serve all'LWT per segnalare online/offline |
| `homeassistant/sensor/<device_id>/.../config` (discovery) | sì | lo richiede Home Assistant |
| `<base_topic>/config` | **no** | si richiede con `cmd/get_config` |

### `cmd/get_config`

- Nuovo topic in ingresso `<base_topic>/cmd/get_config`.
- Il nodo risponde pubblicando la configurazione corrente su `<base_topic>/config`, **senza segreti e senza
  retain**.
- Resta la pubblicazione all'avvio e dopo ogni `set` riuscito (già in ADR-0003 §3).
- Le QoS già scritte nelle pagine restano invariate (`config` QoS 1).

### Pulizia dei retained

Quando cambia `base_topic`, o con il factory reset NVS ([ADR-0005](0005-calibrazione-e-reset.md)), il nodo
cancella i propri topic retained pubblicando un **payload vuoto con retain**, **prima** di lasciare il vecchio
topic. Interessa `status` e i topic di discovery di Home Assistant.

## Conseguenze

- Nessun retained "orfano" sul broker dopo un cambio di topic o un reset.
- Chi si connette dopo l'avvio del nodo non trova `config`: deve inviare `cmd/get_config`.

## Vedi anche

- [MQTT telemetria](../firmware/mqtt-telemetria.md)
- [MQTT configurazione](../firmware/mqtt-configurazione.md)
- [MQTT comandi](../firmware/mqtt-comandi.md)
- [Home Assistant discovery](../firmware/home-assistant-discovery.md)
- [Domande aperte](../domande-aperte.md)
