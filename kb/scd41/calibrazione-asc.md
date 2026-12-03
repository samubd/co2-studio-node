---
titolo: SCD41 — calibrazione automatica (ASC)
tag: [scd41, calibrazione, asc]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — calibrazione automatica (ASC)

L'**Automatic Self-Calibration** è attiva di default.

| Parametro | Valore |
| :--- | :--- |
| Assunzione | esposizione ad aria fresca almeno una volta a settimana |
| Riferimento | ~400 ppm (configurabile) |
| Periodo iniziale | 44 h |
| Periodo standard | 156 h |

- In [Low Power Periodic](modalita-di-misura.md) l'algoritmo ASC resta pienamente operativo.
- Con ASC attivo non serve manutenzione nella vita utile del sensore (vedi
  [specifiche metrologiche](specifiche-metrologiche.md)).
- Comandi: `set_automatic_self_calibration_enabled` / `get_automatic_self_calibration_enabled` (la
  specifica li usa in stato *idle*). Vedi [catalogo comandi](comandi.md).
- La [Web UI](../firmware/web-ui.md) offre un toggle ASC ON/OFF e un campo `ASC Target` (default 400 ppm).
  Il comando `set_automatic_self_calibration_target` (`0x243A`, lettura `0x233F`) esiste nel driver [D]
  ma **non nel datasheet v1.5**: la revision history ([DS] p.26) lo mostra rimosso nella v1.4. Il default
  non è documentato. Da considerare **non supportato ufficialmente**; l'aria fresca di riferimento è
  400 ppm ([DS] p.3, p.13). Decisione aperta: Q-06 in [domande aperte](../domande-aperte.md).

## Cosa fa l'ASC target

Il comando imposta il valore di CO₂ che l'ASC considera "aria fresca" (default 400 ppm). L'aria esterna oggi
è ~420–430 ppm, quindi un target di 420 renderebbe l'ASC più accurata.

**Verifica:** REQ-001-19 della spec 001 (test ACK + set/get, solo RAM). La decisione su `asc_target_ppm` in
MQTT è Q-06; sulla relazione fra "una volta a settimana" e i periodi di 44 h / 156 h c'è una proposta in Q-08
([domande aperte](../domande-aperte.md)).

## Comandi per target e periodi (driver [D])

| Comando | Codice |
| :--- | :--- |
| `set_automatic_self_calibration_target` / `get_...` | `0x243A` / `0x233F` |
| `set_automatic_self_calibration_initial_period` / `get_...` | `0x2445` / `0x2340` |
| `set_automatic_self_calibration_standard_period` / `get_...` | `0x244E` / `0x234B` |

Attesa di 1 ms per ognuno; non eseguibili durante la misura periodica. Dettagli nel
[catalogo comandi](comandi.md). Default dei periodi: 44 h (iniziale) e 156 h (standard), entrambi multipli di 4 h ([DS] p.19–20). L'ASC è
abilitata di default.

Per una calibrazione manuale puntuale vedi [Forced Recalibration](forced-recalibration.md). Le impostazioni
sono in RAM finché non si usa [`persist_settings`](eeprom-e-persistenza.md).

## Fonti

- [DS] https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf (v1.5)
- [D] https://github.com/Sensirion/embedded-i2c-scd4x

## Vedi anche

- [Forced Recalibration](forced-recalibration.md)
- [Modalità di misura](modalita-di-misura.md)
- [EEPROM e persistenza](eeprom-e-persistenza.md)
- [Web UI](../firmware/web-ui.md)
