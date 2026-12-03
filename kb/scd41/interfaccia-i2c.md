---
titolo: SCD41 — interfaccia I2C
tag: [scd41, i2c]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.2, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — interfaccia I2C

| Parametro | Valore |
| :--- | :--- |
| Indirizzo | `0x62` (fisso) |
| Frequenza massima | 400 kHz |
| Unità di dato | word da 16 bit |
| Controllo errori | [CRC-8](crc8.md) su ogni word da 16 bit |

Codici dei comandi e tempi di attesa sono nel [catalogo comandi](comandi.md) (da datasheet [DS] v1.5,
Tab. 9, p.8). Livelli logici: VIH min 0,65 · VDD, VIL max 0,3 · VDD, massimo su SDA/SCL VDD + 0,3 V
([DS] p.4); per le implicazioni vedi [cablaggio](../hardware/cablaggio-scd41.md). I codici comando non
hanno CRC, i dati scritti sì ([CRC-8](crc8.md)).

Fonte: [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf

## Vedi anche

- [CRC-8](crc8.md)
- [Catalogo comandi](comandi.md)
- [Panoramica SCD41](panoramica.md)
- [Resilienza: I2C bus recovery](../firmware/resilienza.md)
