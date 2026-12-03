---
titolo: Firmware — MQTT, comandi remoti
tag: [firmware, mqtt, comandi]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0006-topic-retained.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — MQTT, comandi remoti

Il dispositivo si sottoscrive ai topic `cmd/*` sotto `<base_topic>` ([telemetria](mqtt-telemetria.md)).

**Distinzione:** `<base_topic>/set` è configurazione che resta salvata ([MQTT configurazione](mqtt-configurazione.md));
i topic `cmd/*` sono azioni una tantum.

| Topic | Payload | Effetto | Origine |
| :--- | :--- | :--- | :--- |
| `<base_topic>/cmd/ambient_pressure` | valore numerico in hPa (es. `1018`) | compensazione barometrica dinamica | specifica §4.4 |
| `<base_topic>/cmd/frc` | JSON `{"target_ppm": 420}` | avvia la routine FRC da remoto | specifica §4.4 |
| `<base_topic>/cmd/reboot` | vuoto (qualsiasi payload viene ignorato) | riavvio | ADR-0003 |
| `<base_topic>/cmd/ota` | JSON `{"url": "..."}` | aggiornamento firmware da URL | ADR-0003 |
| `<base_topic>/cmd/sensor_factory_reset` | JSON `{"confirm": true}` | `perform_factory_reset` dell'SCD41 | ADR-0003 |
| `<base_topic>/cmd/get_config` | non definito (da fissare nella spec di produzione) | il nodo pubblica la configurazione corrente su `<base_topic>/config`, senza segreti e senza retain | ADR-0006 |

- La pressione ambiente si applica anche durante le misure periodiche e sovrascrive l'altitudine:
  [compensazione](../scd41/compensazione-temperatura-e-pressione.md).
- La FRC richiede stabilizzazione e una sequenza precisa: [Forced Recalibration](../scd41/forced-recalibration.md).
  Come il firmware garantisca i 3 minuti di stabilizzazione per il comando remoto non è indicato.
- L'OTA con rollback è descritta in [sicurezza](sicurezza.md); il factory reset del sensore in
  [EEPROM e persistenza](../scd41/eeprom-e-persistenza.md).

## Fonti

- Specifica §4.4, [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md) sezione 3 e
  [ADR-0006](../decisions/0006-topic-retained.md) (`cmd/get_config`).

## Vedi anche

- [MQTT configurazione](mqtt-configurazione.md)
- [MQTT telemetria](mqtt-telemetria.md)
- [Forced Recalibration](../scd41/forced-recalibration.md)
- [Compensazione temperatura e pressione](../scd41/compensazione-temperatura-e-pressione.md)
- [Sicurezza](sicurezza.md)
