---
titolo: SCD41 — catalogo dei comandi
tag: [scd41, i2c, comandi]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.3, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §3.2, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §3.5, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §3.6, https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — catalogo dei comandi

Codici e tempi di attesa provengono dal driver C Sensirion [D] (`scd4x_i2c.c` / `scd4x_i2c.h`, v1.2.0,
BSD-3-Clause) e **coincidono con la tabella dei comandi del datasheet** [DS] (v1.5, p.8, Tab. 9), tranne
dove indicato. Durante la misura periodica sono ammessi solo `read_measurement`,
`get_data_ready_status`, `stop_periodic_measurement`, `set_ambient_pressure` e `get_ambient_pressure`
([DS] p.8, p.9, p.12). "Attesa spec" riporta quanto scritto nella specifica originale ("n.i." = non
indicato).

| Comando | Codice hex | Attesa driver [D] | Eseguibile durante misura periodica | Attesa spec | Pagina |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `start_periodic_measurement` | `0x21B1` | 0 | no | n.i. | [modalità](modalita-di-misura.md) |
| `start_low_power_periodic_measurement` | `0x21AC` | 0 | no | n.i. | [modalità](modalita-di-misura.md) |
| `read_measurement` | `0xEC05` | 1 ms | sì | n.i. | [modalità](modalita-di-misura.md) |
| `get_data_ready_status` | `0xE4B8` | 1 ms | sì | n.i. | [modalità](modalita-di-misura.md) |
| `stop_periodic_measurement` | `0x3F86` | 500 ms | sì | 500 ms | [modalità](modalita-di-misura.md) |
| `measure_single_shot` (solo SCD41) | `0x219D` | 5 s | no | ~5 s | [modalità](modalita-di-misura.md) |
| `measure_single_shot_rht_only` (solo SCD41) | `0x2196` | 50 ms | no | ~50 ms | [modalità](modalita-di-misura.md) |
| `set_temperature_offset` | `0x241D` | 1 ms | no | n.i. | [compensazione](compensazione-temperatura-e-pressione.md) |
| `get_temperature_offset` | `0x2318` | 1 ms | no | n.i. | [compensazione](compensazione-temperatura-e-pressione.md) |
| `set_sensor_altitude` | `0x2427` | 1 ms | no | n.i. | [compensazione](compensazione-temperatura-e-pressione.md) |
| `get_sensor_altitude` | `0x2322` | 1 ms | no | n.i. | [compensazione](compensazione-temperatura-e-pressione.md) |
| `set_ambient_pressure` | `0xE000` | 1 ms | sì | n.i. | [compensazione](compensazione-temperatura-e-pressione.md) |
| `get_ambient_pressure` | `0xE000` (stesso codice) | 1 ms | sì | n.i. | [compensazione](compensazione-temperatura-e-pressione.md) |
| `perform_forced_recalibration` | `0x362F` | 400 ms | no | n.i. | [FRC](forced-recalibration.md) |
| `set_automatic_self_calibration_enabled` | `0x2416` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `get_automatic_self_calibration_enabled` | `0x2313` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `set_automatic_self_calibration_target` | `0x243A` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `get_automatic_self_calibration_target` | `0x233F` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `set_automatic_self_calibration_initial_period` | `0x2445` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `get_automatic_self_calibration_initial_period` | `0x2340` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `set_automatic_self_calibration_standard_period` | `0x244E` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `get_automatic_self_calibration_standard_period` | `0x234B` | 1 ms | no | n.i. | [ASC](calibrazione-asc.md) |
| `persist_settings` | `0x3615` | 800 ms | no | 800 ms | [EEPROM](eeprom-e-persistenza.md) |
| `reinit` | `0x3646` | 30 ms | no | n.i. | [EEPROM](eeprom-e-persistenza.md) |
| `perform_factory_reset` | `0x3632` | 1200 ms | no | 1200 ms | [EEPROM](eeprom-e-persistenza.md) |
| `perform_self_test` | `0x3639` | 10 s | no | ~10 s | [panoramica](panoramica.md) |
| `get_serial_number` | `0x3682` | 1 ms | no | n.i. | [panoramica](panoramica.md) |
| `get_sensor_variant` | `0x202F` | 1 ms | no | n.i. (non citato) | [panoramica](panoramica.md) |
| `power_down` (solo SCD41) | `0x36E0` | 1 ms | no | n.i. | [power management](power-management.md) |
| `wake_up` (solo SCD41) | `0x36F6` | 30 ms | solo da sleep | 20 ms, nessun ACK | [power management](power-management.md) |

## Discrepanze con la specifica

1. **`wake_up`:** 30 ms, confermato dal datasheet [DS]; la specifica dice 20 ms ed è da correggere.
2. **`perform_forced_recalibration`:** 400 ms (driver e datasheet); la specifica non cita questa attesa.
3. **`reinit`:** 30 ms (driver e datasheet); la specifica non indica un tempo.

Altre note:

- Power-up e soft reset richiedono 30 ms ([DS] p.6, Tab. 7).
- **ASC target:** i comandi `set_/get_automatic_self_calibration_target` (`0x243A` / `0x233F`) sono nel
  driver ma **non nel datasheet v1.5**: la revision history (p.26) li mostra rimossi nella v1.4. Da
  considerare non supportati ufficialmente (vedi [calibrazione ASC](calibrazione-asc.md)).
- `get_sensor_variant`, i comandi dei periodi ASC e `get_ambient_pressure` non sono citati nella specifica.

## Fonti

- [D] https://github.com/Sensirion/embedded-i2c-scd4x (v1.2.0)
- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, luglio 2023, copia
  SparkFun: non è confermato che sia l'ultima versione sul sito Sensirion)
- Specifica, §2.3, §2.4, §3.2, §3.5, §3.6.

## Vedi anche

- [Panoramica SCD41](panoramica.md)
- [Interfaccia I2C](interfaccia-i2c.md)
- [CRC-8](crc8.md)
- [Libreria Arduino](libreria-arduino.md)
- [Conversioni](conversioni.md)
