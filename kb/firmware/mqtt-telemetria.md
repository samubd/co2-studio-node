---
titolo: Firmware — MQTT, telemetria e stato
tag: [firmware, mqtt, telemetria]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0004-telemetria-media-qos0.md, decisions/0006-topic-retained.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — MQTT, telemetria e stato

## Base topic

`<base_topic>` è configurabile (esempio della specifica: `home/studio/co2_node`). In v1 il valore di
default è `co2/<device_id>` e si imposta via USB ([provisioning](provisioning-usb.md),
[MQTT configurazione](mqtt-configurazione.md)).

## Topic pubblicati

| Topic | QoS | Retained | Contenuto |
| :--- | :--- | :--- | :--- |
| `<base_topic>/status` | 1 | sì | `"online"` all'avvio; il LWT imposta `"offline"` su disconnessione anomala |
| `<base_topic>/telemetry` | 0 | no | payload JSON con la media del periodo |

QoS 0 e nessun retain ([ADR-0004](../decisions/0004-telemetria-media-qos0.md)): siamo in LAN e i messaggi
retained appesantiscono il broker e restano "orfani" quando il nodo cambia topic. La chiave
`retain_telemetry` e il flag della specifica sono **eliminati**.

Per [ADR-0006](../decisions/0006-topic-retained.md) restano retained solo `status` (serve all'LWT per
segnalare online/offline) e il [discovery di Home Assistant](home-assistant-discovery.md); `<base_topic>/config`
non è retained ([MQTT configurazione](mqtt-configurazione.md)). Al cambio di `base_topic` o al factory reset
NVS il nodo cancella `status` e i topic di discovery pubblicando un payload vuoto con retain, prima di
lasciare il vecchio topic. Il cambio di `base_topic` avviene solo via USB e richiede un riavvio: prima il
nodo cancella i retained e si disconnette in modo pulito (il LWT non scatta), poi alla nuova connessione
registra il LWT sul nuovo `status` ([ADR-0006](../decisions/0006-topic-retained.md), Q-16).

## Media nel periodo

Ogni `publish_interval_s` (default **300 s**) si pubblica la **media** delle letture valide raccolte nel
periodo: 10 letture con [low power](../scd41/modalita-di-misura.md), 60 con periodic.

- Sono escluse la prima lettura dopo ogni avvio della misura e le letture con errore (CRC/NACK).
- Senza letture valide nel periodo non si pubblica nulla e si registra un evento nel [log](logging.md).
- `publish_interval_s` è un multiplo della cadenza del sensore (30 s o 5 s).

## Payload `telemetry`

Media dei dati nativi del sensore e diagnostica minima:

```json
{
  "co2_ppm": 742,
  "temperature_c": 22.4,
  "humidity_rh": 48.2,
  "samples": 10,
  "rssi_dbm": -58,
  "uptime_s": 86420
}
```

`samples` è il numero di letture usate per la media. La media è un'aggregazione dei dati nativi, non logica
decisionale ([principi architetturali](principi-architetturali.md)).

L'intervallo `publish_interval_s` si imposta via `<base_topic>/set` ([MQTT configurazione](mqtt-configurazione.md))
o nel [provisioning USB](provisioning-usb.md).

Il client MQTT con LWT (Last Will and Testament) è attivo nello stato `RUNNING`
([macchina a stati](macchina-a-stati.md)). L'auto-discovery opzionale è in
[Home Assistant discovery](home-assistant-discovery.md). I comandi in ingresso sono in
[MQTT comandi](mqtt-comandi.md).

## Fonti

- Specifica §4.4; [ADR-0004](../decisions/0004-telemetria-media-qos0.md), [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md).

## Vedi anche

- [MQTT comandi](mqtt-comandi.md)
- [Home Assistant discovery](home-assistant-discovery.md)
- [Principi architetturali](principi-architetturali.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [Provisioning via USB](provisioning-usb.md)
- [Modalità di misura](../scd41/modalita-di-misura.md)
