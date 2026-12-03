---
titolo: SCD41 — Forced Recalibration (FRC)
tag: [scd41, calibrazione, frc]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.5, https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — Forced Recalibration (FRC)

Calibrazione manuale rispetto a un riferimento noto (esempio della specifica: 420 ppm all'aperto).

## Sequenza obbligatoria

1. Operare in modalità periodica per almeno **3 minuti** in ambiente stabile.
2. Inviare `stop_periodic_measurement` e attendere **500 ms**.
3. Inviare `perform_forced_recalibration(target_ppm)`.
4. Verificare il valore di ritorno: `0xFFFF` indica fallimento.

## Avvio da remoto (MQTT)

Topic `<base_topic>/cmd/frc` con payload JSON `{"target_ppm": 420}`. Dettagli in
[MQTT comandi](../firmware/mqtt-comandi.md).

## Avvio da Web UI (wizard)

Il wizard della [Web UI](../firmware/web-ui.md) ha un campo target ppm e un avvio con **countdown di
3 minuti** (stabilizzazione obbligatoria). L'esito è `OK` + correzione applicata oppure `Errore`.
L'endpoint REST è `/api/sensor/frc` ([API REST](../firmware/api-rest.md)).

## Punti non specificati

- Come riprendere le misure dopo la FRC: _Da completare dal datasheet._
- Come calcolare la "correzione applicata" mostrata dal wizard: non indicato nella specifica.
- Attesa dopo `perform_forced_recalibration` (`0x362F`): **400 ms** nel driver Sensirion [D]. La
  specifica non la cita (discrepanza, vedi [catalogo comandi](comandi.md)); confermato dal datasheet [DS] v1.5 (p.8, Tab. 9).

## Fonti

- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.8)
- [D] https://github.com/Sensirion/embedded-i2c-scd4x

## Vedi anche

- [Calibrazione ASC](calibrazione-asc.md)
- [Modalità di misura](modalita-di-misura.md)
- [MQTT comandi](../firmware/mqtt-comandi.md)
- [Web UI](../firmware/web-ui.md)
- [API REST](../firmware/api-rest.md)
- [Catalogo comandi](comandi.md)
