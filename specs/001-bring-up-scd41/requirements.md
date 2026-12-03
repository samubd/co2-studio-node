# 001 — Bring-up del sensore SCD41: requisiti

**Stato:** bozza (design e task si scrivono dopo il completamento della spec 000 e con il sensore collegato).
**Fonte:** §3 di [specifica originale](../../kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md), riletta per il Wemos S2 mini.
**Prerequisito:** spec [000-ambiente-e-board](../000-ambiente-e-board/requirements.md) completata (CLI seriale, bus I2C, CRC-8 testato).

## Obiettivo

Qualificare il sensore SCD41 con un firmware di test a riga di comando, eseguendo **tutti** i comandi I2C
(anche quelli che il firmware di produzione non userà), prima di sviluppare Wi-Fi, MQTT e Web UI.

## Requisiti

| ID | Requisito | Criterio di accettazione |
| :--- | :--- | :--- |
| REQ-001-01 | Rilevamento sul bus | `i2c scan` a 100 kHz trova `0x62`; test ripetuto a 400 kHz. |
| REQ-001-02 | Integrità CRC-8 | 0 errori CRC su almeno 50 transazioni consecutive. |
| REQ-001-03 | Stabilità alimentazione | Verifica indiretta (nessun oscilloscopio disponibile): 30 min di misura periodica a 5 s con 0 errori I2C/CRC e 0 reset della MCU per brown-out. Il soak test di 24 h con Wi-Fi attivo è rimandato al firmware di produzione. Se fallisce: alimentatore esterno a 3.3 V solo per il sensore, GND in comune (vedi [alimentazione](../../kb/hardware/alimentazione.md)). |
| REQ-001-04 | Identificazione | Dopo `stop_periodic_measurement` + 500 ms, `get_serial_number` restituisce un seriale a 48 bit diverso da `0x000000000000` e `0xFFFFFFFFFFFF`. |
| REQ-001-05 | Auto-diagnosi | `perform_self_test` (~10 s) restituisce esattamente `0x0000`. |
| REQ-001-06 | Misura periodica 5 s | ≥ 10 letture consecutive a cadenza ~5 s, valori plausibili e stabili; prima lettura scartata; `get_data_ready_status` usato prima di ogni lettura. |
| REQ-001-07 | Reattività fisica | Espirando a 20–30 cm: CO₂ > 1500 ppm e RH in aumento, poi rientro verso la baseline in 1–3 min. |
| REQ-001-08 | Misura low power 30 s | ≥ 5 letture consecutive a cadenza ~30 s, coerenti con la modalità 5 s. |
| REQ-001-09 | Single shot | `measure_single_shot` (~5 s) restituisce CO₂, T e RH validi. |
| REQ-001-10 | Single shot RHT-only | `measure_single_shot_rht_only` (~50 ms) restituisce CO₂ = 0 e T, RH validi. |
| REQ-001-11 | Configurazione in RAM | In idle: temperature offset 2.0 °C, altitudine 100 m, ASC 0 → 1 vengono scritti e riletti correttamente. |
| REQ-001-12 | Pressione durante la misura | `set_ambient_pressure(1013)` durante la misura periodica riceve ACK senza interrompere il flusso di letture. |
| REQ-001-13 | Power management | `power_down` in idle, attesa 2 s, `wake_up` (nessun ACK atteso) + **30 ms** (la spec originale dice 20 ms; il datasheet SCD4x v1.5 Tab. 9 indica 30 ms); `get_serial_number` conferma il risveglio. |
| REQ-001-14 | Reinit | Un parametro modificato in RAM (non salvato) torna al valore EEPROM dopo `reinit`. |
| REQ-001-15 | Persistenza | `persist_settings` eseguito **una sola volta**: dopo 800 ms e un power cycle (o `reinit`) il parametro è conservato. |
| REQ-001-16 | Forced recalibration | Dopo > 3 min di misura stabile, FRC restituisce un valore ≠ `0xFFFF`. |
| REQ-001-17 | Factory reset | `perform_factory_reset` come **ultimo** comando, attesa 1200 ms: sensore consegnato in stato di fabbrica. |
| REQ-001-18 | Go / No-Go | Superato solo se: self test = `0x0000`, zero errori CRC/NACK imprevisti, 4 modalità di misura + reattività coerenti, tutti i comandi rispondono come da datasheet. Esito registrato in `kb/tests/`. |

## Vincoli

- `persist_settings` consuma cicli EEPROM (~2000): il test lo esegue una volta sola e il firmware di test non deve mai chiamarlo in automatico.
- Il comando di factory reset deve chiedere conferma esplicita nella CLI.
- Il sensore va montato separato termicamente dalla board (cavo I2C corto, sensore più in basso della MCU).

## Domande aperte

1. **REQ-001-16:** serve un riferimento noto per la FRC (es. aria esterna ≈ 420 ppm, o un secondo strumento).

## Domande chiuse

- **REQ-001-03** (2026-12-03): niente oscilloscopio. Si usa la verifica indiretta; v1 alimentata dal 3V3 della board.
