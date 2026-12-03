---
titolo: Firmware — MQTT, comandi remoti
tag: [firmware, mqtt, comandi]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — MQTT, comandi remoti

Il dispositivo si sottoscrive a due topic sotto `<base_topic>` ([telemetria](mqtt-telemetria.md)).

| Topic | Payload | Effetto |
| :--- | :--- | :--- |
| `<base_topic>/cmd/ambient_pressure` | valore numerico in hPa (esempio: `1018`) | compensazione barometrica dinamica |
| `<base_topic>/cmd/frc` | JSON `{"target_ppm": 420}` | avvia la routine FRC da remoto |

- La pressione ambiente si applica anche durante le misure periodiche e sovrascrive l'altitudine:
  [compensazione](../scd41/compensazione-temperatura-e-pressione.md).
- La FRC richiede stabilizzazione e una sequenza precisa: [Forced Recalibration](../scd41/forced-recalibration.md).
  Come il firmware garantisca i 3 minuti di stabilizzazione per il comando remoto non è indicato nella
  specifica.

## Vedi anche

- [MQTT telemetria](mqtt-telemetria.md)
- [Forced Recalibration](../scd41/forced-recalibration.md)
- [Compensazione temperatura e pressione](../scd41/compensazione-temperatura-e-pressione.md)
- [Web UI](web-ui.md)
