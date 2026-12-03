---
titolo: SCD41 — conversioni e range dei parametri
tag: [scd41, conversioni]
fonti: [https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — conversioni e range dei parametri

## Da valore grezzo a unità fisiche

Valori grezzi a 16 bit restituiti da `read_measurement` ([comandi](comandi.md)):

| Grandezza | Formula |
| :--- | :--- |
| CO₂ [ppm] | raw |
| Temperatura [°C] | −45 + 175 · raw / 65535 |
| Umidità relativa [%] | 100 · raw / 65535 |

## Parametri di configurazione

| Parametro | Range / default |
| :--- | :--- |
| Pressione ambiente | raw = Pa / 100 (cioè hPa); validi 70000–120000 Pa; default 101300 Pa |
| Altitudine | 0–3000 m |
| Temperature offset | default 4 °C; consigliato 0–20 °C; word = offset [°C] · 65535 / 175 ([DS] p.10–11) |
| ASC periodo iniziale | default 44 h |
| ASC periodo standard | default 156 h |
| ASC target | default non documentato (comando assente dal datasheet v1.5) |

Esempio di codifica dell'offset: 5,4 °C → word `0x07E6`, CRC `0x48` ([CRC-8](crc8.md)).

## Data ready

`get_data_ready_status`: dato pronto se gli 11 bit meno significativi sono diversi da 0
(`raw & 0x7FF`). Vedi [modalità di misura](modalita-di-misura.md).

## Fonti

- [D] https://github.com/Sensirion/embedded-i2c-scd4x (v1.2.0)
- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.10–11)

## Vedi anche

- [Catalogo comandi](comandi.md)
- [Compensazione temperatura e pressione](compensazione-temperatura-e-pressione.md)
- [Calibrazione ASC](calibrazione-asc.md)
- [Libreria Arduino](libreria-arduino.md)
