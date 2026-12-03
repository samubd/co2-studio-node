---
titolo: Domande aperte sulla specifica
tag: [spec, domande]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md, decisions/0004-telemetria-media-qos0.md, decisions/0005-calibrazione-e-reset.md, decisions/0006-topic-retained.md]
aggiornato: 2026-12-03
stato: bozza
---

# Domande aperte sulla specifica

Punti ambigui o mancanti emersi durante l'ingest della specifica originale. Ognuno si chiude con una
decisione (ADR in [decisions/](index.md#decisioni-adr)) o con un requisito in `specs/`; a quel punto
qui si aggiunge il link e la voce passa in "Chiuse".

## Aperte

| ID | Domanda | Pagine collegate | Serve per |
| :--- | :--- | :--- | :--- |
| — | Nessuna domanda aperta. | | |

## Chiuse

| ID | Domanda | Risposta | Pagine |
| :--- | :--- | :--- | :--- |
| Q-01 | FRC: la stabilizzazione di 3 min vale anche in Low Power (30 s)? Come si garantisce quando la FRC arriva via MQTT? Come si riprendono le misure dopo? | **D5 della spec 002**: sì, la misura deve essere attiva da ≥ 180 s nella modalità corrente (6 letture in low power). Se non lo è, il task di misura continua a misurare (e a nutrire il watchdog) fino a 180 s; poi `stop`, FRC, `start`, prima lettura scartata, media del periodo azzerata, nessun `persist_settings`. Via MQTT (spec 003) basta chiamare `measure_frc`, la stessa funzione della CLI. | [Misura](firmware/misura.md), [FRC](scd41/forced-recalibration.md), [MQTT comandi](firmware/mqtt-comandi.md) |
| Q-13 | La correzione della FRC sopravvive a un power cycle senza `persist_settings`? | **Sì, è persistente** (fase E del 2026-12-03, [report](tests/001-hil-report-2026-12-03-fase-e.md)): M0 787 ppm (stanza, max-min 6 ppm) → FRC a 587 ppm (`correction_ppm=-199`) → M1 616 → power cycle USB senza `persist` (`reset_reason=poweron`) → M2 662 → factory reset → M3 836. Lo spostamento resta dopo il power cycle (M1−M0 = −171, M2−M3 = −174 ppm); la stanza è salita di ~45 ppm quando l'utente si è avvicinato per il cavo (M3−M0 = +49), il che spiega M2−M1 = +47. Il factory reset la cancella. Quindi, per l'[ADR-0005](decisions/0005-calibrazione-e-reset.md), **nessun `persist_settings` dopo la FRC**: la regola "mai `persist_settings`" dell'ADR-0003 resta senza eccezioni. | [FRC](scd41/forced-recalibration.md), [EEPROM](scd41/eeprom-e-persistenza.md) |
| Q-06 | ASC target (`0x243A`/`0x233F`): supportato dal nostro SCD41? Esporlo come `asc_target_ppm`? | **Supportato** (REQ-001-19, fase C del 2026-12-03): `get` con ACK e CRC validi, valore di fabbrica 400 ppm; `set` a 420 riletto come 420, poi ripristinato (solo RAM). Quindi, come deciso in [ADR-0005](decisions/0005-calibrazione-e-reset.md): chiave `asc_target_ppm` in `set`, default 420 ppm. Evidenza: [report HIL spec 001](tests/001-hil-report-2026-12-03.md). | [Calibrazione ASC](scd41/calibrazione-asc.md), [MQTT configurazione](firmware/mqtt-configurazione.md) |
| Q-15 | Payload di `cmd/get_config`. | Ignorato (anche vuoto); risposta su `<base_topic>/config` senza retain. Vedi [ADR-0006](decisions/0006-topic-retained.md). | [MQTT comandi](firmware/mqtt-comandi.md), [MQTT configurazione](firmware/mqtt-configurazione.md) |
| Q-16 | Cambio di `base_topic` e LWT registrato sul vecchio `status`. | Solo via USB con riavvio: cancella i retained e si disconnette in modo pulito (LWT non scatta), poi LWT sul nuovo `status`. Vedi [ADR-0006](decisions/0006-topic-retained.md). | [MQTT telemetria](firmware/mqtt-telemetria.md), [MQTT configurazione](firmware/mqtt-configurazione.md) |
| Q-17 | `ha_discovery` portato a `false` via `set`. | Il nodo cancella i propri topic di discovery (payload vuoto con retain). Vedi [ADR-0006](decisions/0006-topic-retained.md). | [Home Assistant discovery](firmware/home-assistant-discovery.md) |
| Q-18 | QoS dei topic di discovery HA. | QoS 1 con retain, come `status`. Vedi [ADR-0006](decisions/0006-topic-retained.md). | [Home Assistant discovery](firmware/home-assistant-discovery.md) |
| Q-02 | Wizard FRC: da dove si ricava la "correzione applicata"? | Superata da ADR-0003: Web UI / AP rimandati alla v2. | [FRC](scd41/forced-recalibration.md), [Web UI](firmware/web-ui.md) |
| Q-03 | Il single shot non compare né nella Web UI né nella macchina a stati: è escluso dalla produzione? | Non usato in v1; lo sviluppo è nel backlog B-01 ([backlog](../specs/backlog.md)). Vedi [ADR-0004](decisions/0004-telemetria-media-qos0.md). | [Modalità di misura](scd41/modalita-di-misura.md) |
| Q-04 | Relazione fra intervallo di pubblicazione MQTT e cadenza del sensore (5/30 s)? | Si pubblica ogni 300 s la media delle letture valide del periodo; letture ogni 30 s, 10 per media (confermato dall'utente). Vedi [ADR-0004](decisions/0004-telemetria-media-qos0.md). | [MQTT telemetria](firmware/mqtt-telemetria.md) |
| Q-05 | Pressione ambiente solo via MQTT, Web UI solo altitudine: è voluto? | Superata da ADR-0003: Web UI / AP rimandati alla v2; ora la pressione solo via MQTT è coerente. | [Compensazione](scd41/compensazione-temperatura-e-pressione.md), [MQTT comandi](firmware/mqtt-comandi.md) |
| Q-07 | AP_CONFIG_MODE: cosa succede dopo 10 min senza credenziali e dopo i 30 s falliti? | Superata da ADR-0003: Web UI / AP rimandati alla v2; stato `UNPROVISIONED` e backoff infinito. | [Macchina a stati](firmware/macchina-a-stati.md) |
| Q-08 | ASC "almeno una volta a settimana" contro periodi di 44 h / 156 h: quale vale? | ASC attiva con i periodi di default (44 h alla prima calibrazione, 156 h = "una volta a settimana"); via MQTT solo `asc_enabled`, periodi solo da CLI USB. Vedi [ADR-0005](decisions/0005-calibrazione-e-reset.md). | [Calibrazione ASC](scd41/calibrazione-asc.md) |
| Q-09 | Telemetria: QoS 0 o 1? Retain sì o no? | QoS 0 senza retain. Vedi [ADR-0004](decisions/0004-telemetria-media-qos0.md). | [MQTT telemetria](firmware/mqtt-telemetria.md) |
| Q-10 | API REST: mancano metodi, parametri e formati di risposta. | Superata da ADR-0003: Web UI / AP rimandati alla v2 (API REST inclusa). | [API REST](firmware/api-rest.md) |
| Q-11 | Tempo di attesa dopo `reinit` non indicato; 800/1200/20 ms solo nei test. | `reinit`: 30 ms dal driver Sensirion; `wake_up`: 30 ms (la spec dice 20 ms). Confermato dal datasheet v1.5 Tab. 9. | [EEPROM](scd41/eeprom-e-persistenza.md), [Comandi](scd41/comandi.md) |
| Q-14 | Quali topic sono retained? | `status` retained (LWT) e discovery HA retained; telemetria e `config` senza retain, con `cmd/get_config` per richiedere la configurazione. Al cambio di `base_topic` o al factory reset NVS il nodo cancella i propri retained (payload vuoto) prima di lasciare il topic. Vedi [ADR-0006](decisions/0006-topic-retained.md). | [MQTT telemetria](firmware/mqtt-telemetria.md), [MQTT configurazione](firmware/mqtt-configurazione.md), [Home Assistant discovery](firmware/home-assistant-discovery.md) |
| Q-12 | Factory reset NVS da pulsante fisico: comportamento dettagliato? | BOOT (GPIO0) premuto a scheda accesa: < 5 s ignorata; ≥ 5 s LED lampeggia veloce; rilascio fra 5 e 15 s cancella il namespace di configurazione in NVS, i propri retained e riavvia in `UNPROVISIONED`; > 15 s annullato. Stessa funzione via USB: `config reset --confirm`. Vedi [ADR-0005](decisions/0005-calibrazione-e-reset.md). | [Sicurezza](firmware/sicurezza.md) |
