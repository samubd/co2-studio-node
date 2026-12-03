---
titolo: SCD41 — compensazione di temperatura, altitudine e pressione
tag: [scd41, compensazione]
fonti: [../tests/001-hil-report-2026-12-03.md, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4]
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

## Valori letti sul sensore (spec 001, fase C)

Letti in idle sul nostro sensore prima di ogni modifica: `temp_offset` = **4,00 °C** (valore di fabbrica),
`altitude` = 0 m, `pressure_hpa` = **0** (compensazione non impostata; resta 0 anche dopo `reinit`). `set temp_offset 2.0`,
`altitude 100` e `pressure 1013` (anche durante la misura) sono accettati e riletti. Un `powerdown` + `wakeup`
riporta i parametri in RAM ai valori di EEPROM (offset 2,00 → 4,00, altitudine 100 → 0). Osservazione: in low
power la temperatura letta è scesa da ~16 a ~11 °C in 2,5 min (meno autoriscaldamento) rispetto alla misura periodic
(~14 °C): a parità di offset, T e RH dipendono dalla modalità. Evidenza: [report HIL spec 001](../tests/001-hil-report-2026-12-03.md).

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
