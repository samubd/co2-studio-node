---
titolo: SCD41 — power management
tag: [scd41, alimentazione, power]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §3.5, https://github.com/Sensirion/embedded-i2c-scd4x, https://github.com/Sensirion/arduino-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — power management

Sequenza usata nel test di bring-up (§3.5):

1. In stato *idle*, inviare `power_down`.
2. Attendere 2 s.
3. Inviare `wake_up`. Da datasheet **non restituisce ACK** su I2C: attendere 20 ms prima del comando
   successivo.
4. Verificare il risveglio leggendo `get_serial_number`.

**Tempo di attesa:** dopo `wake_up` si attendono **30 ms**, confermato dal datasheet ([DS] p.8, Tab. 9).
La specifica dice 20 ms: va corretta a 30 ms. Il sensore non dà ACK ([DS] p.19: "the SCD4x does not
acknowledge the wake_up command"; il risveglio si verifica leggendo il serial number) e il driver ignora
l'esito della scrittura. Corrente in `power_down`: non documentata. Con la [libreria Arduino](libreria-arduino.md) `wakeUp()` può restituire un errore: va
ignorato, poi si attendono 30 ms. `wake_up` è valido solo da sleep.

**Osservato nel bring-up (2026-12-03, [report HIL fase C](../tests/001-hil-report-2026-12-03.md)):** dopo
`power_down` + `wake_up` i parametri in RAM tornano ai valori della EEPROM (offset 2,00 → 4,00 °C, altitudine
100 → 0 m), come dopo un `reinit`. Chi usa `power_down` deve riscrivere la configurazione dopo il risveglio.

La specifica non prevede l'uso di `power_down` nel firmware di produzione. Per i consumi vedi
[alimentazione e consumi](alimentazione-e-consumi.md).

## Fonti

- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.8 e p.19).
- [D] https://github.com/Sensirion/embedded-i2c-scd4x, [L] https://github.com/Sensirion/arduino-i2c-scd4x

## Vedi anche

- [Alimentazione e consumi](alimentazione-e-consumi.md)
- [Catalogo comandi](comandi.md)
- [Interfaccia I2C](interfaccia-i2c.md)
