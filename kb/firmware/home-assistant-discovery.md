---
titolo: Firmware — Home Assistant MQTT Auto-Discovery
tag: [firmware, mqtt, home-assistant]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0006-topic-retained.md]
aggiornato: 2026-12-05
stato: bozza
---

# Firmware — Home Assistant MQTT Auto-Discovery

Funzione **opzionale**. Il flag *Auto-Discovery* è la chiave `ha_discovery` di `<base_topic>/set`
([MQTT configurazione](mqtt-configurazione.md)) e si può impostare anche nel
[provisioning USB](provisioning-usb.md) ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)).

- Pubblicazione su `homeassistant/sensor/<device_id>/.../config`, con flag retained e **QoS 1**, come `status` ([ADR-0006](../decisions/0006-topic-retained.md), Q-18).
- Riguarda i soli 3 sensori nativi: CO₂, temperatura, umidità.
- Il resto del percorso del topic (`...`) e il formato del payload non sono specificati.
- **Pulizia** ([ADR-0006](../decisions/0006-topic-retained.md)): quando cambia `base_topic`, o con il
  factory reset NVS, il nodo cancella i propri topic di discovery pubblicando un payload vuoto con retain,
  prima di lasciare il vecchio topic. Lo stesso vale per `<base_topic>/status`.
- **`ha_discovery` portato a `false` via `set`:** il nodo cancella i propri topic di discovery (payload
  vuoto con retain) e Home Assistant rimuove le entità (ADR-0006, Q-17).

## Implementazione (spec 003 T2, D7)

Tre topic `homeassistant/sensor/<device_id>/{co2,temperature,humidity}/config` (QoS 1, retain), payload di
`mqttnode_json_discovery` (valori finti):

```json
{"name":"CO2","has_entity_name":true,"unique_id":"co2-a1b2c3_co2","state_topic":"co2/co2-a1b2c3/telemetry",
 "value_template":"{{ value_json.co2_ppm }}","availability_topic":"co2/co2-a1b2c3/status",
 "payload_available":"online","payload_not_available":"offline","device_class":"carbon_dioxide",
 "unit_of_measurement":"ppm","state_class":"measurement",
 "device":{"identifiers":["co2-a1b2c3"],"name":"co2-a1b2c3","model":"SCD41 + S2 mini","sw_version":"1.2.3"}}
```

Quando si pubblica:

- **alla connessione**, se `ha.discovery` è vero (se è falso non si pubblica nulla);
- **a ogni cambio di `ha.discovery`**, da `set` o da USB (callback di cambio configurazione del componente `config`):
  vero → 3 payload, falso → 3 payload vuoti retained, che fanno sparire le entità;
- **prima di un riavvio per reset o cambio di `base_topic`**: payload vuoti, vedi
  [MQTT comandi](mqtt-comandi.md).

La disponibilità segue `<base>/status`, quindi con il LWT le entità diventano `unavailable`. La visibilità delle
entità in Home Assistant si verifica con l'utente (T5).

La telemetria a cui i sensori si riferiscono è descritta in [MQTT telemetria](mqtt-telemetria.md).

## Vedi anche

- [MQTT telemetria](mqtt-telemetria.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [Provisioning via USB](provisioning-usb.md)
