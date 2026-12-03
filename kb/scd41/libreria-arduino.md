---
titolo: SCD41 — libreria Arduino Sensirion
tag: [scd41, libreria, arduino]
fonti: [https://github.com/Sensirion/arduino-i2c-scd4x]
aggiornato: 2026-12-03
stato: obsoleto
---

# SCD41 — libreria Arduino Sensirion

> **Non usata nel progetto:** si usa ESP-IDF nativo con il driver C ufficiale Sensirion, vedi [ADR-0002](../decisions/0002-framework-esp-idf-nativo.md). Pagina conservata come riferimento.

## Dati generali

| Voce | Valore |
| :--- | :--- |
| Repository | https://github.com/Sensirion/arduino-i2c-scd4x |
| Versione | v1.1.0 (2025-07-01) |
| Header | `src/SensirionI2cScd4x.h` |
| Dipendenza | Sensirion Core |
| Classe | `SensirionI2cScd4x` |
| Inizializzazione | `begin(Wire, 0x62)` |

La v1.0.0 (2025-01-30) ha introdotto breaking changes rispetto alle versioni 0.x.

## Metodi

Tutti restituiscono `int16_t` (0 = OK). Esistono anche varianti `*Raw`. La libreria copre tutti i
comandi del [catalogo](comandi.md).

| Metodo | Comando |
| :--- | :--- |
| `startPeriodicMeasurement` | `start_periodic_measurement` |
| `readMeasurement(co2, T, RH)` | `read_measurement` |
| `stopPeriodicMeasurement` | `stop_periodic_measurement` |
| `setTemperatureOffset` / `getTemperatureOffset` | `set_/get_temperature_offset` |
| `setSensorAltitude` / `getSensorAltitude` | `set_/get_sensor_altitude` |
| `setAmbientPressure` / `getAmbientPressure` | `set_/get_ambient_pressure` |
| `performForcedRecalibration` | `perform_forced_recalibration` |
| `setAutomaticSelfCalibrationEnabled` / `get...` | `set_/get_automatic_self_calibration_enabled` |
| `set/getAutomaticSelfCalibrationTarget` | `set_/get_automatic_self_calibration_target` |
| `set/getAutomaticSelfCalibrationInitialPeriod` | `..._initial_period` |
| `set/getAutomaticSelfCalibrationStandardPeriod` | `..._standard_period` |
| `startLowPowerPeriodicMeasurement` | `start_low_power_periodic_measurement` |
| `getDataReadyStatus` | `get_data_ready_status` |
| `persistSettings` | `persist_settings` |
| `getSerialNumber` | `get_serial_number` |
| `performSelfTest` | `perform_self_test` |
| `performFactoryReset` | `perform_factory_reset` |
| `reinit` | `reinit` |
| `getSensorVariant` | `get_sensor_variant` |
| `measureSingleShot` | `measure_single_shot` |
| `measureSingleShotRhtOnly` | `measure_single_shot_rht_only` |
| `measureAndReadSingleShot` | `measure_single_shot` + lettura |
| `powerDown` | `power_down` |
| `wakeUp` | `wake_up` |

## Nota su `wakeUp()`

Il sensore non dà ACK al `wake_up`: `wakeUp()` può restituire un errore. Va ignorato, poi si attendono
30 ms ([power management](power-management.md)).

## Fonti

- [L] https://github.com/Sensirion/arduino-i2c-scd4x

## Vedi anche

- [Catalogo comandi](comandi.md)
- [Power management](power-management.md)
- [Stack tecnologico](../firmware/stack-tecnologico.md)
