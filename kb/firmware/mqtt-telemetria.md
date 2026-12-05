---
titolo: Firmware — MQTT, telemetria e stato
tag: [firmware, mqtt, telemetria]
fonti: [../firmware/components/mqttnode/mqttnode_client.c, ../specs/003-mqtt/design.md, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0004-telemetria-media-qos0.md, decisions/0006-topic-retained.md]
aggiornato: 2026-12-05
stato: bozza
---

# Firmware — MQTT, telemetria e stato

## Client e connessione (spec 003 T2)

Componente `mqttnode` (`mqttnode_client.c`), client `esp-mqtt` (`espressif/mqtt` 1.1.0 dal component manager: in IDF
6.1 non è nel core). MQTT 3.1.1, keepalive 60 s, nessun TLS, buffer 1 KB, `client_id` = `device_id`; utente e
password solo se non vuoti. Parte quando lo stato diventa `RUNNING` (`mqttnode_link(true)` da `on_link`) e si ferma
con il Wi-Fi (`mqttnode_link(false)`). Se `mqtt.host` è vuoto non parte (`mqtt=disabled`).

- **Riconnessione nostra**, non di esp-mqtt (`disable_auto_reconnect`): a ogni caduta o tentativo fallito un timer
  attende `backoff_delay_s` di `netmgr` (5, 10, 30, poi 60 s per sempre), poi `esp_mqtt_client_reconnect`. Mai
  riavvii. Dopo una connessione riuscita il backoff riparte da 5 s. La macchina a stati è pura
  (`mqttnode_conn.c`, testata sul PC).
- **Task:** il task di esp-mqtt smista solo eventi e copia i messaggi in ingresso in una coda; un task di lavoro
  (`mqttw`, 6 KB di stack) pubblica e esegue `set` e comandi. La FRC gira in un terzo task, creato al bisogno.
- **Eventi del log:** `mqtt: connesso`, `mqtt: disconnesso <motivo>`, `mqtt: tentativo <n> fra <s> s`,
  `telemetria: scartata (mqtt non connesso)`, `mqtt: set ok|errore`, `mqtt: cmd <nome> <esito>` (elenco in
  [design 003](../../specs/003-mqtt/design.md)). Nessun segreto.
- **`status`:** `mqtt=disabled|connecting|connected mqtt_reconnects=<n>`.
- **Connessione:** pubblica `online` (QoS 1, retain), sottoscrive `<base>/set` e `<base>/cmd/<nome>` (QoS 1),
  pubblica `config` alla prima connessione dall'avvio e la discovery se `ha.discovery` è vero.
- **LWT:** `offline` su `<base>/status`, QoS 1, retain. Con `cmd/reboot` il nodo pubblica `offline` da sé prima di
  disconnettersi in modo pulito (il LWT non scatta con un DISCONNECT).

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
- **Broker non connesso:** la media si scarta con l'evento `telemetria: scartata (mqtt non connesso)`, senza
  accodamento. La pubblicazione (QoS 0, senza retain) è del task di lavoro: il task di misura non attende la rete.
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
