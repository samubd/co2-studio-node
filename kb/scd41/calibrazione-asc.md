---
titolo: SCD41 — calibrazione automatica (ASC)
tag: [scd41, calibrazione, asc]
fonti: [../tests/001-hil-report-2026-12-03.md, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, decisions/0005-calibrazione-e-reset.md, https://github.com/Sensirion/embedded-i2c-scd4x, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf]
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

**Verifica:** REQ-001-19 della spec 001 (test ACK + set/get, solo RAM).

## Decisioni ([ADR-0005](../decisions/0005-calibrazione-e-reset.md))

- ASC **attiva** con i periodi di default: 44 h (prima calibrazione dopo l'avvio) e 156 h (~6,5 giorni, il
  "una volta a settimana" della specifica). Chiude Q-08.
- Via MQTT si espone solo `asc_enabled` ([MQTT configurazione](../firmware/mqtt-configurazione.md)); i
  periodi si cambiano solo dalla CLI USB.
- Se lo studio non vede aria esterna per una settimana intera: ASC disattivata e FRC periodiche
  ([FRC](forced-recalibration.md)).
- **ASC target (Q-06), condizionata al test:** se REQ-001-19 conferma che il sensore supporta il comando
  (`0x243A` / `0x233F`), si aggiunge la chiave `asc_target_ppm` a `<base_topic>/set` con default **420 ppm**.
  Altrimenti la chiave non esiste e l'ASC usa il riferimento interno (400 ppm). Q-06 resta in
  [domande aperte](../domande-aperte.md).

## Esito della prova sul sensore (REQ-001-19, 2026-12-03)

Il nostro SCD41 (seriale `0x98ab79073bde`, variante `0x1441`) **supporta** `get/set` dell'ASC target: valore di
fabbrica **400 ppm**, `set` a 420 riletto come 420 e ripristinato a 400 (solo RAM). Valori di fabbrica di
`asc_enabled`=1, `asc_initial_period`=44 h, `asc_standard_period`=156 h. Dopo `reinit` tutti tornano ai valori
iniziali. Evidenza: [report HIL spec 001](../tests/001-hil-report-2026-12-03.md) (fase C). Q-06 è quindi
chiusa: vale il primo caso dell'[ADR-0005](../decisions/0005-calibrazione-e-reset.md) (chiave `asc_target_ppm`, default 420 ppm).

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
