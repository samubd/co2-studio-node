---
titolo: Cablaggio dell'SCD41
tag: [hardware, cablaggio, i2c]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.2, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.5, https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf, https://documentation.espressif.com/esp32-s2_datasheet_en.pdf]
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

Le pull-up vanno sempre verso 3,3 V, **mai verso 5 V / VBUS**: l'ESP32-S2 ha un massimo assoluto di
3,6 V ([E] p.48) e VIH min 0,75 · VDD ([E] p.49).

## Cablaggio v1

Il modulo SCD41 non è ancora identificato (sensore nudo o breakout).

| SCD41 | S2 mini | Note |
| :--- | :--- | :--- |
| VCC / VIN / VDD (pin di alimentazione IN del modulo, non un'eventuale uscita "3Vo") | 3V3 | |
| GND | GND | |
| SDA | GPIO33 (serigrafia "33") | |
| SCL | GPIO35 (serigrafia "35") | |

```text
   Wemos S2 mini                 Modulo SCD41
  +-------------+               +-------------+
  |         3V3 |---------------| VCC/VIN/VDD |
  |         GND |---------------| GND         |
  |  GPIO33 (SDA)|--------------| SDA         |
  |  GPIO35 (SCL)|--------------| SCL         |
  +-------------+               +-------------+
```

### Pull-up

- Se il modulo le ha già (quasi tutti i breakout) non servono.
- Con sensore nudo o modulo senza pull-up: 4,7 kΩ da SDA a 3V3 e da SCL a 3V3.
- **Mai verso 5 V / VBUS.**
- Per confronto, l'esempio applicativo del datasheet SCD41 usa 10 kΩ verso VDD ([DS] p.5, Fig. 1).

### Condensatori

- Sensore nudo: 100 µF + 100 nF fra VDD e GND, vicinissimi al sensore.
- Breakout: il 100 µF fra VCC e GND del modulo è consigliato (rispettando la polarità). Per la v1 si può
  partire senza e aggiungerlo se i test mostrano errori.

### Cavi e montaggio

- Cavi corti, al massimo 20 cm.
- Sensore separato dalla board e più in basso (calore, spec §2.5): vedi
  [meccanica e posizionamento](meccanica-e-posizionamento.md).
- Cablare con la board scollegata dalla USB.

L'ESP32-S2 ha due controller I2C ([E] p.4). Assegnazione dei pin: [pinout](pinout.md). Per il budget di
corrente e la scelta di alimentazione vedi [alimentazione](alimentazione.md).

## Da confermare quando si conosce il modello

Se il modulo ha un regolatore proprio, si potrà valutare di alimentarlo da VBUS 5 V per scaricare il
ME6211 della board, **solo se le pull-up del modulo vanno al suo 3,3 V** (altrimenti il bus I2C
salirebbe oltre il massimo assoluto di 3,6 V dell'ESP32-S2).

> **Delta S2 mini:** bus a 3,3 V con pull-up verso 3,3 V, mai a 5 V (massimo assoluto 3,6 V sui pin).
> Vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Fonti

- Specifica, §2.5, §4.2.
- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.4–5)
- [E] https://documentation.espressif.com/esp32-s2_datasheet_en.pdf (v1.9, p.4, 48, 49)
- Variant Arduino: https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h
- Decisioni dell'utente del 2026-12-03 (cablaggio v1).

## Vedi anche

- [Pinout](pinout.md)
- [Alimentazione](alimentazione.md)
- [Interfaccia I2C SCD41](../scd41/interfaccia-i2c.md)
- [Alimentazione e consumi SCD41](../scd41/alimentazione-e-consumi.md)
- [Meccanica e posizionamento](meccanica-e-posizionamento.md)
