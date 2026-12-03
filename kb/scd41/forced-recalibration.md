---
titolo: SCD41 — Forced Recalibration (FRC)
tag: [scd41, calibrazione, frc]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.5, https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0005-calibrazione-e-reset.md]
aggiornato: 2026-12-03
stato: verificato
---

# SCD41 — Forced Recalibration (FRC)

Calibrazione manuale rispetto a un riferimento noto (esempio della specifica: 420 ppm all'aperto).

## Sequenza obbligatoria

1. Operare in modalità periodica per almeno **3 minuti** in ambiente stabile.
2. Inviare `stop_periodic_measurement` e attendere **500 ms**.
3. Inviare `perform_forced_recalibration(target_ppm)`.
4. Verificare il valore di ritorno: `0xFFFF` indica fallimento.

## Avvio in v1

Secondo l'[ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md) la FRC si avvia in due modi:

- via MQTT: topic `<base_topic>/cmd/frc` con payload JSON `{"target_ppm": 420}`. Dettagli in
  [MQTT comandi](../firmware/mqtt-comandi.md);
- dalla CLI USB del bring-up.

## Wizard della Web UI (rimandato alla v2)

La specifica prevede un wizard nella [Web UI](../firmware/web-ui.md) con campo target ppm, **countdown di
3 minuti** (stabilizzazione obbligatoria) ed esito `OK` + correzione applicata oppure `Errore`, tramite
l'endpoint `/api/sensor/frc` ([API REST](../firmware/api-rest.md)). Web UI e API REST sono rimandate alla v2.

## Punti non specificati

- Come riprendere le misure dopo la FRC: `start_periodic_measurement` subito dopo; nel bring-up le letture erano già spostate dalla prima (fase E, [report](../tests/001-hil-report-2026-12-03-fase-e.md)).
- Come calcolare la "correzione applicata" prevista dal wizard della specifica: non indicato.

## Persistenza della correzione (Q-13, verificata)

La correzione della FRC **sopravvive a un power cycle senza `persist_settings`**: il sensore la salva da sé. Il factory reset la cancella. Bring-up del 2026-12-03 (fase E, [report](../tests/001-hil-report-2026-12-03-fase-e.md)): M0 787 ppm (stanza, max-min 6 ppm) → FRC a 587 ppm (`correction_ppm=-199`) → M1 616 → power cycle USB senza `persist` (`reset_reason=poweron`) → M2 662 → factory reset → M3 836. Lo spostamento resta dopo il power cycle (M1−M0 = −171, M2−M3 = −174 ppm); la stanza è salita di ~45 ppm quando l'utente si è avvicinato per il cavo (M3−M0 = +49), il che spiega M2−M1 = +47.

Quindi, per l'[ADR-0005](../decisions/0005-calibrazione-e-reset.md), il firmware **non** chiama `persist_settings` dopo la FRC. Ogni FRC scrive comunque la EEPROM del sensore: va fatta solo su richiesta esplicita, pochi eventi l'anno ([EEPROM](eeprom-e-persistenza.md)).

Altre osservazioni: con riferimento −200 ppm dalla lettura, `correction_ppm` vale −199 ma le letture si spostano di ~−171 ppm. Dopo un'accensione la CO₂ letta parte ~35 ppm più alta e si assesta in ~1 min.

## Tempi

- Attesa dopo `perform_forced_recalibration` (`0x362F`): **400 ms** nel driver Sensirion [D]. La
  specifica non la cita (discrepanza, vedi [catalogo comandi](comandi.md)); confermato dal datasheet [DS] v1.5 (p.8, Tab. 9).

## Fonti

- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.8)
- [D] https://github.com/Sensirion/embedded-i2c-scd4x

## Vedi anche

- [Calibrazione ASC](calibrazione-asc.md)
- [Modalità di misura](modalita-di-misura.md)
- [MQTT comandi](../firmware/mqtt-comandi.md)
- [Web UI (rimandata alla v2)](../firmware/web-ui.md)
- [API REST (rimandata alla v2)](../firmware/api-rest.md)
- [Catalogo comandi](comandi.md)
