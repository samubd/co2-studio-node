---
titolo: SCD41 — specifiche metrologiche
tag: [scd41, metrologia]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.2]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — specifiche metrologiche

## CO₂

| Parametro | Valore |
| :--- | :--- |
| Range di uscita | 0–40000 ppm |
| Range specificato per l'accuratezza | 400–5000 ppm |
| Ripetibilità tipica | ±10 ppm |

Accuratezza:

| Intervallo | Accuratezza |
| :--- | :--- |
| 400–1000 ppm | ±(50 ppm + 2,5%) |
| 1001–2000 ppm | ±(50 ppm + 3%) |
| 2001–5000 ppm | ±(40 ppm + 5%) |

## Temperatura e umidità

| Grandezza | Range | Accuratezza tipica |
| :--- | :--- | :--- |
| Temperatura | da −10 a +60 °C | ±0,8 °C |
| Umidità relativa | 0–100 %RH | ±6 %RH |

La misura richiede la compensazione dell'offset termico: vedi
[compensazione temperatura e pressione](compensazione-temperatura-e-pressione.md).

## Tempi di risposta (τ63%)

| Grandezza | τ63% |
| :--- | :--- |
| CO₂ | 60 s |
| Umidità relativa | 90 s |
| Temperatura | 120 s |

Dipendono dal design meccanico del contenitore.

## Vita utile

Superiore a 10 anni. Nessuna manutenzione richiesta con [ASC](calibrazione-asc.md) attivo.

## Vedi anche

- [Panoramica SCD41](panoramica.md)
- [Modalità di misura](modalita-di-misura.md)
- [Calibrazione ASC](calibrazione-asc.md)
