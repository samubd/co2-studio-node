---
titolo: Cablaggio dell'SCD41
tag: [hardware, cablaggio, i2c]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.2, https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf, https://documentation.espressif.com/esp32-s2_datasheet_en.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# Cablaggio dell'SCD41

## Requisiti (spec §4.2)

- Bus I2C a 100 kHz.
- Pull-up da 4,7 kΩ su SDA/SCL, se non presenti sul breakout.
- Condensatori 100 µF + 100 nF in prossimità dei pin VDD/GND dell'SCD41.

## Alimentazione a 3,3 V

Il sensore va alimentato a **3,3 V**. Motivo: i livelli I2C dell'SCD41 sono VIH min 0,65 · VDD e VIL max
0,3 · VDD, con tensione massima su SDA/SCL di VDD + 0,3 V ([DS] p.4). Con il sensore a 5 V, VIH = 3,25 V:
un bus a 3,3 V avrebbe 50 mV di margine, quindi marginale.

Le pull-up vanno sempre verso 3,3 V, **mai verso 5 V**: l'ESP32-S2 ha un massimo assoluto di 3,6 V
([E] p.48) e VIH min 0,75 · VDD ([E] p.49).

## Pull-up

- Spec: 4,7 kΩ, se non presenti sul breakout.
- Esempio applicativo del datasheet SCD41: 10 kΩ verso VDD ([DS] p.5, Fig. 1).

## Collegamenti

| Pin SCD41 | Pin Wemos S2 mini |
| :--- | :--- |
| SDA | GPIO33 (SDA) |
| SCL | GPIO35 (SCL) |
| VDD | 3V3 |
| GND | GND |

Assegnazione dei pin: [pinout](pinout.md). L'ESP32-S2 ha due controller I2C ([E] p.4).

> **Nota:** modulo SCD41 da definire: sensore nudo o breakout? Da questa scelta dipendono pull-up,
> regolatore e condensatori. Per il budget di corrente vedi [alimentazione](alimentazione.md).

> **Delta S2 mini:** bus a 3,3 V con pull-up verso 3,3 V, mai a 5 V (massimo assoluto 3,6 V sui pin).
> Vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Fonti

- Specifica, §4.2.
- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.4–5)
- [E] https://documentation.espressif.com/esp32-s2_datasheet_en.pdf (v1.9, p.4, 48, 49)
- Variant Arduino: https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h

## Vedi anche

- [Pinout](pinout.md)
- [Alimentazione](alimentazione.md)
- [Interfaccia I2C SCD41](../scd41/interfaccia-i2c.md)
- [Alimentazione e consumi SCD41](../scd41/alimentazione-e-consumi.md)
- [Meccanica e posizionamento](meccanica-e-posizionamento.md)
