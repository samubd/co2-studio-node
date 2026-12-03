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
- Pull-up da 4,7 kΩ su SDA/SCL, se non presenti sul breakout (il modulo in uso ha già 10 kΩ, vedi sotto).
- Condensatori 100 µF + 100 nF in prossimità dei pin VDD/GND dell'SCD41.

## Alimentazione a 3,3 V

Il sensore va alimentato a **3,3 V**. Motivo: i livelli I2C dell'SCD41 sono VIH min 0,65 · VDD e VIL max
0,3 · VDD, con tensione massima su SDA/SCL di VDD + 0,3 V ([DS] p.4). Con il sensore a 5 V, VIH = 3,25 V:
un bus a 3,3 V avrebbe 50 mV di margine, quindi marginale.

Le pull-up vanno sempre verso 3,3 V, **mai verso 5 V / VBUS**: l'ESP32-S2 ha un massimo assoluto di
3,6 V ([E] p.48) e VIH min 0,75 · VDD ([E] p.49).

## Cablaggio v1

Il modulo è il breakout TENSTAR ROBOT (da foto del prodotto), descritto in
[modulo SCD41 TENSTAR](modulo-scd41-tenstar.md). L'header del modulo ha l'ordine **GND, VCC, SCL, SDA**:
attenzione, SCL viene prima di SDA.

| Pin header (ordine) | Modulo | S2 mini | Note |
| :--- | :--- | :--- | :--- |
| 1 | GND | GND | |
| 2 | VCC | **3V3** | Obbligatorio 3V3, mai VBUS (vedi sotto) |
| 3 | SCL | GPIO35 (serigrafia "35") | |
| 4 | SDA | GPIO33 (serigrafia "33") | |

```text
   Wemos S2 mini                 Modulo SCD41 (header)
  +---------------+             +-------------+
  |           GND |-------------| 1 GND       |
  |           3V3 |-------------| 2 VCC       |
  | GPIO35 (SCL)  |-------------| 3 SCL       |
  | GPIO33 (SDA)  |-------------| 4 SDA       |
  +---------------+             +-------------+
```

### Pull-up

- Il modulo ha già due pull-up da 10 kΩ (R1, R2 "103", da foto): **quelle esterne da 4,7 kΩ non servono**.
  Il datasheet SCD41 usa 10 kΩ verso VDD nell'esempio applicativo ([DS] p.5, Fig. 1).
- **Dedotto, non verificato sulle piste:** le pull-up vanno verso VCC. Per questo VCC deve stare a 3V3.
- **Mai verso 5 V / VBUS.**
- A 100 kHz (default) 10 kΩ vanno bene fino a C_b ≈ 118 pF; a 400 kHz serve C_b ≲ 35 pF, al limite con
  cavi di ~20 cm. Calcoli e rimedi (4,7 kΩ o 2,2 kΩ in parallelo) in
  [modulo SCD41 TENSTAR](modulo-scd41-tenstar.md). Verifica: T6 della spec 000.

### Condensatori

- Il modulo ha un condensatore C1, valore non indicato (da foto).
- Il 100 µF fra VCC e GND del modulo resta consigliato (rispettando la polarità). Per la v1 si può
  partire senza e aggiungerlo se i test mostrano errori.
- Per un eventuale sensore nudo: 100 µF + 100 nF fra VDD e GND, vicinissimi al sensore.

### Cavi e montaggio

- Cavi corti, al massimo 20 cm.
- Sensore separato dalla board e più in basso (calore, spec §2.5): vedi
  [meccanica e posizionamento](meccanica-e-posizionamento.md).
- Cablare con la board scollegata dalla USB.

L'ESP32-S2 ha due controller I2C ([E] p.4). Assegnazione dei pin: [pinout](pinout.md). Per il budget di
corrente e la scelta di alimentazione vedi [alimentazione](alimentazione.md).

## Alimentazione da VBUS: esclusa

Il modulo non ha regolatore (da foto) e le pull-up sono dedotte verso VCC: con VCC a 5 V il bus I2C
salirebbe oltre il massimo assoluto di 3,6 V dell'ESP32-S2. L'alimentazione da VBUS è quindi possibile
solo con un traslatore di livello; la v1 resta a 3V3. Dettagli in
[modulo SCD41 TENSTAR](modulo-scd41-tenstar.md).

> **Delta S2 mini:** bus a 3,3 V con pull-up verso 3,3 V, mai a 5 V (massimo assoluto 3,6 V sui pin).
> Vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Fonti

- Specifica, §2.5, §4.2.
- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.4–5)
- [E] https://documentation.espressif.com/esp32-s2_datasheet_en.pdf (v1.9, p.4, 48, 49)
- Variant Arduino: https://raw.githubusercontent.com/espressif/arduino-esp32/master/variants/lolin_s2_mini/pins_arduino.h
- Decisioni dell'utente del 2026-12-03 (cablaggio v1).
- Foto della pagina prodotto del modulo (viste il 2026-12-03): vedi [modulo SCD41 TENSTAR](modulo-scd41-tenstar.md).

## Vedi anche

- [Modulo SCD41 TENSTAR](modulo-scd41-tenstar.md)
- [Pinout](pinout.md)
- [Alimentazione](alimentazione.md)
- [Interfaccia I2C SCD41](../scd41/interfaccia-i2c.md)
- [Alimentazione e consumi SCD41](../scd41/alimentazione-e-consumi.md)
- [Meccanica e posizionamento](meccanica-e-posizionamento.md)
