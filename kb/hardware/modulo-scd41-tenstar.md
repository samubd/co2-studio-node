---
titolo: Modulo SCD41 TENSTAR ROBOT (breakout AliExpress)
tag: [hardware, scd41, modulo, i2c]
fonti: [https://it.aliexpress.com/item/1005009897956849.html (foto del prodotto, viste il 2026-12-03), https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf, https://documentation.espressif.com/esp32-s2_datasheet_en.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# Modulo SCD41 TENSTAR ROBOT

Modulo indicato dall'utente come quello in uso, variante SCD41 (PCB blu, confermata dall'utente il
2026-12-03). I dati sotto vengono dalle **foto della pagina prodotto**
AliExpress (viste il 2026-12-03), non da misure sul pezzo fisico. Le deduzioni sono marcate come tali.
Stato `bozza` perché la pagina mescola fatti da foto e deduzioni.

## Dati da foto del prodotto

- Produttore e marchio: TENSTAR ROBOT.
- Titolo: "SCD40 SCD41 Modulo sensore di gas 2.4-5.5V ... Comunicazione I2C".
- Due varianti: **SCD40** (PCB viola, "400-2000ppm") e **SCD41** (PCB blu, "400-5000ppm"). Sul retro c'è
  la serigrafia "SCD41 CO2 IIC".
- Header a 4 pin, passo 2,54 mm, in quest'ordine: **GND, VCC, SCL, SDA**.
- Componenti visibili: U1 (sensore), C1 (condensatore, valore non indicato), R1 e R2 marcate "103", cioè
  10 kΩ, sulle linee SCL/SDA.
- Nessun regolatore di tensione visibile: oltre a U1, C1, R1, R2 non c'è altro.

## Deduzioni (da verificare col multimetro quando serve)

- **Dedotto:** senza regolatore, VCC alimenta direttamente il VDD del sensore. L'intervallo dichiarato
  2,4–5,5 V coincide con quello del VDD dell'SCD4x ([panoramica](../scd41/panoramica.md),
  [alimentazione e consumi](../scd41/alimentazione-e-consumi.md)).
- **Dedotto:** R1 e R2 sono pull-up verso VCC, configurazione standard; non verificata sulle piste.

## Conseguenze

1. **VCC va collegato obbligatoriamente al 3V3 della S2 mini.** Con VCC a 5 V le pull-up (dedotte verso
   VCC) porterebbero SDA/SCL a 5 V, oltre il massimo assoluto di 3,6 V dell'ESP32-S2 ([E] p.48).
   L'alimentazione da VBUS non è possibile senza un traslatore di livello.
2. **Pull-up esterne da 4,7 kΩ non servono:** il modulo ha le sue da 10 kΩ, come nell'esempio applicativo
   del datasheet ([DS] p.5, Fig. 1).
3. **Tempo di salita** (stima di calcolo, t_r ≈ 0,8473 · R · C_b, con R = 10 kΩ):

   | Modo | Frequenza | t_r max | Capacità di bus C_b ammessa |
   | :--- | :--- | :--- | :--- |
   | Standard-mode | 100 kHz | 1000 ns | fino a ≈ 118 pF |
   | Fast-mode | 400 kHz | 300 ns | ≲ 35 pF |

   A 400 kHz il limite è al bordo con cavi di ~20 cm più le capacità dei pin. Il default a 100 kHz va
   bene; a 400 kHz potrebbero servire pull-up esterne più forti (4,7 kΩ o 2,2 kΩ in parallelo). Lo
   verificherà la T6 della spec 000.

   **Esito reale (T6, 2026-12-03):** con il cablaggio attuale (pull-up da 10 kΩ del modulo + interne di riserva)
   20 scan consecutive a 400 kHz trovano `0x62` senza errori (20/20), come a 100 kHz. La probe di IDF gira sempre a
   100 kHz, quindi ogni indirizzo trovato è riconfermato a 400 kHz (indirizzo + W). Prova di solo indirizzo, tempo di
   salita non misurato: nessuna pull-up esterna necessaria per ora. Dettagli: [bus I2C](../firmware/i2c.md).
4. **Il picco di 205 mA del sensore pesa direttamente sul 3V3 della board** (ME6211), perché il modulo
   non ha regolatore. Budget in [alimentazione](alimentazione.md). C1 ha valore ignoto: resta valido il
   consiglio di aggiungere 100 µF fra VCC e GND del modulo se i test mostrano errori.
5. **Variante in uso: SCD41, PCB blu**, confermata dall'utente il 2026-12-03. Resta la verifica firmware
   con `get_sensor_variant` nella spec 001.

## Fonti

- Foto della pagina prodotto: https://it.aliexpress.com/item/1005009897956849.html (viste il 2026-12-03).
- [DS] Sensirion, SCD4x Datasheet v1.5: https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf
- [E] Espressif, ESP32-S2 Series Datasheet v1.9: https://documentation.espressif.com/esp32-s2_datasheet_en.pdf

## Vedi anche

- [Cablaggio dell'SCD41](cablaggio-scd41.md)
- [Alimentazione del nodo](alimentazione.md)
- [SCD41 — interfaccia I2C](../scd41/interfaccia-i2c.md)
