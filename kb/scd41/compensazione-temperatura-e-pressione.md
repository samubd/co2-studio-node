---
titolo: SCD41 — compensazione di temperatura, altitudine e pressione
tag: [scd41, compensazione]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — compensazione di temperatura, altitudine e pressione

## Temperature offset

`set_temperature_offset` (solo in stato *idle*) corregge l'autoriscaldamento e il calore dell'elettronica
su temperatura e umidità relativa. Lettura con `get_temperature_offset`. Nella [Web UI](../firmware/web-ui.md)
il campo è in °C con step 0,1.

## Altitudine

`set_sensor_altitude` imposta l'altitudine in metri s.l.m., solo in *idle*. Lettura con `get_sensor_altitude`.

## Pressione ambiente

`set_ambient_pressure` imposta la pressione in hPa e si può eseguire **anche durante le misure
periodiche**. Sovrascrive l'altitudine. Da remoto si usa il topic MQTT
`<base_topic>/cmd/ambient_pressure` ([MQTT comandi](../firmware/mqtt-comandi.md)).

## Riepilogo

| Comando | Stato richiesto | Unità |
| :--- | :--- | :--- |
| `set_temperature_offset` | idle | °C |
| `set_sensor_altitude` | idle | m s.l.m. |
| `set_ambient_pressure` | anche in misura | hPa |

Questi comandi modificano solo la RAM: per renderli permanenti vedi
[EEPROM e persistenza](eeprom-e-persistenza.md).

## Vedi anche

- [Catalogo comandi](comandi.md)
- [EEPROM e persistenza](eeprom-e-persistenza.md)
- [Modalità di misura](modalita-di-misura.md)
- [MQTT comandi](../firmware/mqtt-comandi.md)
- [Web UI](../firmware/web-ui.md)
