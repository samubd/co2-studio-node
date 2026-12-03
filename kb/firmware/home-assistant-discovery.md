---
titolo: Firmware — Home Assistant MQTT Auto-Discovery
tag: [firmware, mqtt, home-assistant]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0006-topic-retained.md]
aggiornato: 2026-12-03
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

La telemetria a cui i sensori si riferiscono è descritta in [MQTT telemetria](mqtt-telemetria.md).

## Vedi anche

- [MQTT telemetria](mqtt-telemetria.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [Provisioning via USB](provisioning-usb.md)
