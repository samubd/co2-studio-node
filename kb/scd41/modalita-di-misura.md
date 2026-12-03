---
titolo: SCD41 — modalità di misura
tag: [scd41, misura]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.3, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.3, decisions/0004-telemetria-media-qos0.md, https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — modalità di misura

| Modalità | Comando di avvio | Cadenza | Corrente media (3,3 V) | Note |
| :--- | :--- | :--- | :--- | :--- |
| Periodic (standard) | `start_periodic_measurement` | 1 lettura / 5 s | ~15 mA | Maggiore autoriscaldamento interno |
| Low Power Periodic | `start_low_power_periodic_measurement` | 1 lettura / 30 s | ~3,2 mA | Scelta di default in produzione; minimizza l'autoriscaldamento; ASC pienamente operativo |
| Single shot | `measure_single_shot` | su richiesta, ~5 s per CO₂+T+RH | — | Esclusiva SCD41 |
| Single shot RHT-only | `measure_single_shot_rht_only` | su richiesta, ~50 ms per T+RH | — | Restituisce `CO2 = 0` e T/RH validi |

Tutte le letture si ottengono con `read_measurement`. Codici hex: vedi [catalogo comandi](comandi.md).

## Regole di lettura

- **Scartare sempre la prima lettura** dopo l'avvio delle misure (requisito Sensirion).
- Prima di leggere si interroga `get_data_ready_status`. Il firmware di produzione lo fa con polling non
  bloccante, poi scarta la prima lettura, verifica il [CRC-8](crc8.md) e pubblica via MQTT
  (stato `RUNNING` della [macchina a stati](../firmware/macchina-a-stati.md)).
- **Regola del data ready** (driver [D]): il dato è pronto se gli 11 bit meno significativi della risposta
  di `get_data_ready_status` sono diversi da 0 (`raw & 0x7FF`). Vedi [conversioni](conversioni.md).
- **Comandi ammessi durante la misura periodica** ([DS] p.8, p.9, p.12): solo `read_measurement`,
  `get_data_ready_status`, `stop_periodic_measurement`, `set_ambient_pressure` e `get_ambient_pressure`.
  Per tutti gli altri si ferma prima la misura.
- **Single shot:** il primo single shot dopo un power cycle va scartato ([DS] p.17). Con single shot
  dopo un power cycle l'ASC non è disponibile.
- All'avvio il firmware parte in Low Power Periodic (30 s), oppure in Periodic (5 s) se configurato.
- Per fermare le misure periodiche: `stop_periodic_measurement`, poi attesa di 500 ms.

## Modalità usate in v1

Secondo l'[ADR-0004](../decisions/0004-telemetria-media-qos0.md):

- si usano solo **periodic (5 s)** e **low power periodic (30 s)**; il default è **low power**;
- il **single shot** non serve alla v1: sviluppo nel [backlog](../../specs/backlog.md) (B-01);
- la cadenza low power è **fissa a 30 s**, decisa dal sensore: si usano tutte le letture, perché leggere
  ogni 60 s scarterebbe un campione su due senza risparmiare energia;
- la modalità si sceglie con la chiave `measure_mode` ([MQTT configurazione](../firmware/mqtt-configurazione.md));
- la telemetria pubblica la media delle letture valide ogni 300 s ([MQTT telemetria](../firmware/mqtt-telemetria.md)).

La specifica prevedeva la scelta nella [Web UI](../firmware/web-ui.md), rimandata alla v2.

## Fonti

- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5)
- [D] https://github.com/Sensirion/embedded-i2c-scd4x

## Vedi anche

- [Alimentazione e consumi](alimentazione-e-consumi.md)
- [Calibrazione ASC](calibrazione-asc.md)
- [Forced Recalibration](forced-recalibration.md)
- [Catalogo comandi](comandi.md)
- [Conversioni](conversioni.md)
- [Macchina a stati](../firmware/macchina-a-stati.md)
