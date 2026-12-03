---
titolo: SCD41 — alimentazione e consumi
tag: [scd41, alimentazione, consumi]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.2, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.3, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.2, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — alimentazione e consumi

## Tensioni

| Parametro | Valore | Fonte |
| :--- | :--- | :--- |
| Alimentazione VDD | 2,4–5,5 V (tipica 3,3 V) | spec §2.2, [DS] p.4 |
| Ripple massimo | 30 mV picco-picco | [DS] p.4 |

Il datasheet raccomanda un LDO separato per il sensore ([DS] p.5).

**Alimentare l'SCD41 a 3,3 V.** I livelli I2C sono VIH min 0,65 · VDD e VIL max 0,3 · VDD; la tensione
massima su SDA/SCL è VDD + 0,3 V ([DS] p.4). Con il sensore a 5 V, VIH = 3,25 V: un bus a 3,3 V avrebbe
solo 50 mV di margine, quindi è marginale. Vedi [cablaggio SCD41](../hardware/cablaggio-scd41.md).

> **Delta S2 mini:** l'ESP32-S2 ha un massimo assoluto di 3,6 V sui pin, quindi il bus I2C resta a
> 3,3 V e non va mai tirato a 5 V. Vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Correnti ([DS] p.4, Tab. 4), tipica / massima

| Modalità | a 3,3 V | a 5 V |
| :--- | :--- | :--- |
| Picco (corrente sostenuta, impulso IR) | 175 / 205 mA | 115 / 137 mA |
| Periodic (1 lettura / 5 s) | 15 / 18 mA | 11 / 13 mA |
| Low Power Periodic (1 lettura / 30 s) | 3,2 / 3,5 mA | 2,8 / 3 mA |
| Single shot (una misura ogni 5 min) | 0,45 / 0,5 mA | 0,36 / 0,4 mA |

Corrente in `power_down`: non documentata nel datasheet.

Dettagli sulle modalità: [modalità di misura](modalita-di-misura.md). La modalità periodic ha maggiore
autoriscaldamento interno, che influisce sulla [compensazione della temperatura](compensazione-temperatura-e-pressione.md).

## Condensatori di disaccoppiamento

100 µF + 100 nF in prossimità dei pin VDD/GND dell'SCD41 (spec §4.2). Il budget di corrente
dell'intero nodo è in [alimentazione hardware](../hardware/alimentazione.md).

## Fonti

- Specifica, §2.2, §2.3, §4.2.
- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, luglio 2023, copia
  SparkFun: non è confermato che sia l'ultima versione sul sito Sensirion).

## Vedi anche

- [Modalità di misura](modalita-di-misura.md)
- [Power management](power-management.md)
- [Specifiche metrologiche](specifiche-metrologiche.md)
- [Alimentazione hardware](../hardware/alimentazione.md)
