---
titolo: Alimentazione del nodo
tag: [hardware, alimentazione]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.2, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.2, https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf, https://static.chipdip.ru/lib/787/DOC012787341.pdf, https://documentation.espressif.com/esp32-s2_datasheet_en.pdf, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# Alimentazione del nodo

## Percorso

USB-C 5 V (VBUS) → regolatore ME6211C33 (U2, SOT23-5) → rail 3V3, con uscita da 10 µF (C18) [S].

## Regolatore ME6211C33 [ME]

| Parametro | Valore |
| :--- | :--- |
| Corrente | 500 mA tipici con VIN 4,3 V e VOUT 3,3 V |
| Massimo assoluto | 600 mA |
| Dropout | 120 mV a 100 mA; 260 mV a 200 mA |
| Protezioni | limitatore di corrente con foldback; corrente di cortocircuito 70 mA tip.; protezione termica non citata |

## Carichi

| Voce | Valore | Fonte |
| :--- | :--- | :--- |
| Requisito della specifica | LDO 3,3 V da almeno 800 mA – 1 A | spec §4.2 |
| Picco SCD41 (impulso IR, corrente sostenuta) | 175 mA tip. / 205 mA max a 3,3 V | [DS] p.4 |
| Wi-Fi TX 802.11b 1 Mbps a 19,5 dBm | 310 mA | [E] Tab. 5-7 |
| Wi-Fi TX 802.11g 54 Mbps a 15 dBm | 220 mA | [E] Tab. 5-7 |
| Wi-Fi TX 802.11n HT20 MCS7 a 13 dBm | 200 mA | [E] Tab. 5-7 |
| Wi-Fi RX | ~63–68 mA | [E] |

> **Delta S2 mini:** il regolatore della board regge 500 mA tipici (massimo assoluto 600 mA), meno dei
> 800 mA – 1 A richiesti dalla specifica (§4.2). Vedi
> [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Caso peggiore

205 mA (picco SCD41) + 310 mA (Wi-Fi TX 802.11b) = **515 mA**, oltre i 500 mA del regolatore. Il
sensore e il Wi-Fi possono essere in picco insieme, con rischio di cali di tensione su VDD. Il requisito
del bring-up è VDD non sotto 3,3 V ± 5% durante i picchi IR (spec §3.1). La verifica è prevista in
REQ-001-03.

## Mitigazioni, in ordine

1. LDO 3,3 V separato per il sensore, alimentato da VBUS (raccomandato anche dal datasheet SCD41, p.5).
2. Limitare la potenza TX del Wi-Fi.
3. Condensatori 100 µF + 100 nF vicino ai pin VDD/GND del sensore, come da spec §4.2.

## Scelta per la v1

Il sensore si alimenta dal **3V3 della board** (alimentazione standard).

> **Modulo in uso:** il breakout TENSTAR non ha regolatore (da foto), quindi non si può alimentare da
> VBUS e il picco di 205 mA del sensore ricade interamente sul 3V3 della board (ME6211). Vedi
> [modulo SCD41 TENSTAR](modulo-scd41-tenstar.md).

**Verifica indiretta.** Non c'è un oscilloscopio, quindi REQ-001-03 si verifica così:

1. 30 min di misura periodica a 5 s con 0 errori I2C/CRC e 0 reset della MCU per brown-out;
2. più avanti, un soak test di 24 h con Wi-Fi attivo.

**Piano B.** Se i test falliscono: alimentatore esterno a 3,3 V solo per il sensore, con GND in comune con
la board. Il cablaggio v1 è in [cablaggio SCD41](cablaggio-scd41.md).

## Fonti

- Decisioni dell'utente del 2026-12-03 (scelta v1).
- Specifica, §2.2, §3.1, §4.2.
- [S] https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf
- [ME] Microne ME6211 datasheet V20: https://static.chipdip.ru/lib/787/DOC012787341.pdf (p.1, 5, 9)
- [E] Espressif, ESP32-S2 Series Datasheet v1.9: https://documentation.espressif.com/esp32-s2_datasheet_en.pdf (p.51)
- [DS] Sensirion, SCD4x Datasheet v1.5: https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf
  (copia SparkFun; non è confermato che sia l'ultima versione sul sito Sensirion)

## Vedi anche

- [Alimentazione e consumi SCD41](../scd41/alimentazione-e-consumi.md)
- [Cablaggio SCD41](cablaggio-scd41.md)
- [Wemos S2 mini](wemos-s2-mini.md)
