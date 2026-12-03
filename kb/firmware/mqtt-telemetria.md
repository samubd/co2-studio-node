---
titolo: Firmware — MQTT, telemetria e stato
tag: [firmware, mqtt, telemetria]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — MQTT, telemetria e stato

## Base topic

`<base_topic>` è configurabile (esempio: `home/studio/co2_node`), dalla sezione MQTT della
[Web UI](web-ui.md).

## Topic pubblicati

| Topic | QoS | Retained | Contenuto |
| :--- | :--- | :--- | :--- |
| `<base_topic>/status` | 1 | sì | `"online"` all'avvio; il LWT imposta `"offline"` su disconnessione anomala |
| `<base_topic>/telemetry` | 0 o 1 | non indicato (flag *Retain telemetry* in Web UI) | payload JSON |

## Payload `telemetry`

Solo dati nativi del sensore e diagnostica minima:

```json
{
  "co2_ppm": 742,
  "temperature_c": 22.4,
  "humidity_rh": 48.2,
  "rssi_dbm": -58,
  "uptime_s": 86420
}
```

Il client MQTT con LWT (Last Will and Testament) è attivo nello stato `RUNNING`
([macchina a stati](macchina-a-stati.md)). L'auto-discovery opzionale è in
[Home Assistant discovery](home-assistant-discovery.md). I comandi in ingresso sono in
[MQTT comandi](mqtt-comandi.md).

## Vedi anche

- [MQTT comandi](mqtt-comandi.md)
- [Home Assistant discovery](home-assistant-discovery.md)
- [Principi architetturali](principi-architetturali.md)
- [Web UI](web-ui.md)
