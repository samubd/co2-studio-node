---
titolo: SCD41 — EEPROM e persistenza
tag: [scd41, eeprom]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §3.6, decisions/0005-calibrazione-e-reset.md, https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — EEPROM e persistenza

I comandi di configurazione modificano **solo la RAM volatile** del sensore.

## `persist_settings`

- Salva la configurazione in EEPROM.
- Limite di circa 2000 cicli di scrittura.
- **Vincolo firmware:** non chiamarlo mai al boot, ma solo su esplicita modifica dell'utente.
- Attesa dopo il comando: 800 ms (§3.6, test di bring-up).
- **Nessuna eccezione per la FRC** ([ADR-0005](../decisions/0005-calibrazione-e-reset.md), Q-13 chiusa): la correzione della [FRC](forced-recalibration.md) è già persistente senza `persist_settings`.
- Verificato nel bring-up (fase E del 2026-12-03, [report](../tests/001-hil-report-2026-12-03-fase-e.md)): un parametro salvato con `persist_settings` (`altitude` 100) resta dopo `reinit` e dopo un power cycle USB.

## `reinit`

Ricarica i valori dall'EEPROM, scartando le modifiche non salvate in RAM. Il firmware lo esegue
all'avvio, dopo `stop_periodic_measurement` ([macchina a stati](../firmware/macchina-a-stati.md)). Tempo di
attesa: **30 ms** nel driver Sensirion [D] (la specifica non lo indica; confermato dal datasheet [DS] v1.5, p.8, Tab. 9).
La EEPROM garantisce almeno 2000 cicli di scrittura [D].

## `perform_factory_reset`

Riporta il sensore allo stato di fabbrica. Attesa di 1200 ms. Verificato nel bring-up: ripristina tutti i parametri (`temp_offset` 4.00, `altitude` 0, ASC 1, 44/156 h, ASC target 400) e cancella la correzione della FRC. Nella [Web UI](../firmware/web-ui.md) è il
pulsante *Factory Reset Sensore*. Non va confuso con il Factory Reset NVS del dispositivo
([sicurezza](../firmware/sicurezza.md)).

## Fonti

- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5, p.8)
- [D] https://github.com/Sensirion/embedded-i2c-scd4x

## Vedi anche

- [Compensazione temperatura e pressione](compensazione-temperatura-e-pressione.md)
- [Calibrazione ASC](calibrazione-asc.md)
- [Catalogo comandi](comandi.md)
- [Sicurezza firmware](../firmware/sicurezza.md)
