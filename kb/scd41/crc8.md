---
titolo: SCD41 — checksum CRC-8
tag: [scd41, i2c, crc]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.2, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — checksum CRC-8

Ogni word da 16 bit scambiata sull'[interfaccia I2C](interfaccia-i2c.md) è protetta da un CRC-8.

## Parametri ([DS] p.21, Tab. 37)

| Parametro | Valore |
| :--- | :--- |
| Larghezza | 8 bit |
| Polinomio | `0x31` |
| Valore iniziale (init) | `0xFF` |
| Riflessione in ingresso e uscita | nessuna |
| XOR finale | `0x00` |
| Ambito | le 2 byte della word che precede il CRC |

Esempio: CRC(`0xBEEF`) = `0x92`.

- I codici comando non hanno CRC.
- I dati scritti verso il sensore hanno il CRC.

Nel firmware la verifica del CRC-8 fa parte del ciclo di lettura ([macchina a stati](../firmware/macchina-a-stati.md),
stato `RUNNING`). Dopo 3 errori consecutivi di lettura o CRC-8 scatta la
[recovery del bus I2C](../firmware/resilienza.md).

## Fonti

- Specifica, §2.2.
- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.21).

## Vedi anche

- [Interfaccia I2C](interfaccia-i2c.md)
- [Resilienza](../firmware/resilienza.md)
- [Macchina a stati](../firmware/macchina-a-stati.md)
- [Conversioni](conversioni.md)
