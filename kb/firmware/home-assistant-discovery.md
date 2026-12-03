---
titolo: Firmware — Home Assistant MQTT Auto-Discovery
tag: [firmware, mqtt, home-assistant]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — Home Assistant MQTT Auto-Discovery

Funzione **opzionale**, attivabile dalla sezione MQTT della [Web UI](web-ui.md) (flag *Auto-Discovery*).

- Pubblicazione su `homeassistant/sensor/<device_id>/.../config`, con flag retained.
- Riguarda i soli 3 sensori nativi: CO₂, temperatura, umidità.
- Il resto del percorso del topic (`...`) e il formato del payload non sono specificati.

La telemetria a cui i sensori si riferiscono è descritta in [MQTT telemetria](mqtt-telemetria.md).

## Vedi anche

- [MQTT telemetria](mqtt-telemetria.md)
- [Web UI](web-ui.md)
