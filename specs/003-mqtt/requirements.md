# 003 — MQTT, OTA e Home Assistant: requisiti

**Stato:** bozza (2026-12-03, rivista il 2026-12-05), da approvare.
**Fonte:** §4.4 e §4.6 della [specifica originale](../../kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md), con
[ADR-0003](../../kb/decisions/0003-configurazione-v1-senza-web-ui.md), [ADR-0004](../../kb/decisions/0004-telemetria-media-qos0.md),
[ADR-0005](../../kb/decisions/0005-calibrazione-e-reset.md), [ADR-0006](../../kb/decisions/0006-topic-retained.md).
**Prerequisito:** spec [002](../002-nodo-base/requirements.md) completata.

## Obiettivo

Collegare il nodo base al broker MQTT della LAN: telemetria, stato con LWT, configurazione via `set`, comandi
`cmd/*`, aggiornamento OTA con rollback, discovery di Home Assistant. Con questa spec la v1 è completa.

## Requisiti

| ID | Requisito | Criterio di accettazione |
| :--- | :--- | :--- |
| REQ-003-01 | Connessione | In `RUNNING` il nodo si connette a `mqtt.host:mqtt.port` (utente e password facoltativi, senza TLS); se il broker non risponde riprova con backoff 5, 10, 30, 60 s senza riavvio; evento nel log a ogni connessione e caduta. `status` mostra lo stato MQTT. |
| REQ-003-02 | Stato e LWT | LWT `offline` su `<base>/status` (QoS 1, retain); `online` alla connessione. Scollegando la board, il broker pubblica `offline` entro ~1,5 × keepalive. |
| REQ-003-03 | Telemetria | A ogni media del periodo (spec 002) si pubblica su `<base>/telemetry` (QoS 0, senza retain) il JSON di ADR-0004 (`co2_ppm`, `temperature_c`, `humidity_rh`, `samples`, `rssi_dbm`, `uptime_s`). Broker non connesso: la media si scarta (evento nel log). |
| REQ-003-04 | `set` | JSON con le chiavi `measure_mode`, `temp_offset_c`, `altitude_m`, `asc_enabled`, `asc_target_ppm`, `publish_interval_s`, `ha_discovery`: tutto o niente con la validazione della spec 002, salvataggio in NVS, applicazione a caldo, risposta su `<base>/set/result` (QoS 1) `{"ok":true}` o `{"ok":false,"error":"..."}`. Chiavi di rete o sconosciute → errore, nulla applicato. |
| REQ-003-05 | `config` | Configurazione senza segreti su `<base>/config` (QoS 1, senza retain) all'avvio, dopo ogni `set` riuscito e su `cmd/get_config`. |
| REQ-003-06 | `cmd/ambient_pressure` | Payload numerico in hPa (700–1200): applicato al sensore durante la misura (non salvato); fuori range → evento nel log, nulla applicato. |
| REQ-003-07 | `cmd/frc` | `{"target_ppm": 400–2000}`: stessa procedura della CLI (spec 002, D5); esito su `<base>/cmd/frc/result` `{"ok":true,"correction_ppm":n}` o errore. |
| REQ-003-08 | `cmd/reboot`, `cmd/sensor_factory_reset` | `reboot`: disconnessione pulita e riavvio. `sensor_factory_reset` solo con `{"confirm":true}`: factory reset dell'SCD41, poi riapplicazione dei parametri della NVS. Esiti su `.../result`. |
| REQ-003-09 | OTA | `cmd/ota` `{"url":"http(s)://..."}`: download nella partizione libera, riavvio, nuovo firmware marcato valido solo dopo la prima connessione MQTT riuscita entro 5 min, altrimenti rollback automatico. Esiti e versione su `.../result` e nel log. |
| REQ-003-10 | Discovery HA | Con `ha_discovery=true`: 3 entità (CO₂, temperatura, umidità) su `homeassistant/sensor/<device_id>/<sensore>/config` (QoS 1, retain) con disponibilità da `<base>/status`. `ha_discovery=false` via `set` → topic cancellati (payload vuoto, retain). Le entità compaiono in Home Assistant. |
| REQ-003-11 | Pulizia dei retained | Con il reset della configurazione (pulsante o CLI) e al cambio di `mqtt.base_topic` via USB: se connesso, il nodo cancella `status` e discovery (payload vuoto, retain) e si disconnette in modo pulito prima del riavvio (ADR-0006, Q-16). |
| REQ-003-12 | Stabilità | 24 h collegato al broker: telemetria ogni 5 min senza buchi, nessun riavvio, heap minimo stabile. |

## Fuori ambito

TLS verso il broker, pubblicazione del log su MQTT, Web UI (v2, [backlog](../backlog.md)).
