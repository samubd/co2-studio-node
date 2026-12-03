---
titolo: Firmware — MQTT, telemetria e stato
tag: [firmware, mqtt, telemetria]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md]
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
| `<base_topic>/telemetry` | 0 o 1 | non indicato (chiave `retain_telemetry`, vedi sotto) | payload JSON |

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

Il flag *Retain telemetry* e l'intervallo di pubblicazione sono le chiavi `retain_telemetry` e
`publish_interval_s` di `<base_topic>/set` ([MQTT configurazione](mqtt-configurazione.md)) e si possono
impostare anche nel [provisioning USB](provisioning-usb.md) ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)).

Il client MQTT con LWT (Last Will and Testament) è attivo nello stato `RUNNING`
([macchina a stati](macchina-a-stati.md)). L'auto-discovery opzionale è in
[Home Assistant discovery](home-assistant-discovery.md). I comandi in ingresso sono in
[MQTT comandi](mqtt-comandi.md).

## Vedi anche

- [MQTT comandi](mqtt-comandi.md)
- [Home Assistant discovery](home-assistant-discovery.md)
- [Principi architetturali](principi-architetturali.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [Provisioning via USB](provisioning-usb.md)
