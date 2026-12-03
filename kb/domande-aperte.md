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
| Q-01 | FRC: la stabilizzazione di 3 min vale anche in Low Power (30 s)? Come si garantisce quando la FRC arriva via MQTT? Come si riprendono le misure dopo? | [FRC](scd41/forced-recalibration.md), [MQTT comandi](firmware/mqtt-comandi.md) | Produzione |
| Q-06 | ASC target: il comando `0x243A` esiste nel driver ma non nel datasheet v1.5 (rimosso nella v1.4). Lo esponiamo come chiave `asc_target_ppm` in `<base_topic>/set` o no? **Spiegazione:** il comando imposta il valore di CO₂ che l'ASC considera "aria fresca" (default 400 ppm). L'aria esterna oggi è ~420–430 ppm, quindi un target di 420 renderebbe l'ASC più accurata. **Decisa (ADR-0005), in attesa di verifica:** se REQ-001-19 conferma il supporto, chiave `asc_target_ppm` in `set`, default 420. **Verifica:** REQ-001-19 della spec 001 (test ACK + set/get, solo RAM). Vedi [ADR-0005](decisions/0005-calibrazione-e-reset.md). | [Calibrazione ASC](scd41/calibrazione-asc.md), [MQTT configurazione](firmware/mqtt-configurazione.md) | Spec 001 |
| Q-13 | La correzione della FRC sopravvive a un power cycle senza `persist_settings`? Da verificare nel bring-up (REQ-001-15/16). **Spiegazione:** la FRC dice al sensore "adesso la CO₂ vera è X ppm"; il sensore calcola una correzione e la applica a tutte le letture successive. Se la correzione resta solo in RAM, si perde al primo riavvio (es. blackout), perché in produzione non usiamo `persist_settings` (ADR-0003). **Decisa (ADR-0005), in attesa di verifica:** se la correzione è volatile, `persist_settings` subito dopo una FRC riuscita (pochi eventi l'anno, impatto trascurabile sui ~2000 cicli). Verifica: spec 001, fase E. Vedi [ADR-0005](decisions/0005-calibrazione-e-reset.md). | [FRC](scd41/forced-recalibration.md), [EEPROM](scd41/eeprom-e-persistenza.md) | Spec 001 |
| Q-15 | Payload di `cmd/get_config`. **Proposta:** payload ignorato (anche vuoto), come `cmd/reboot`; risposta su `<base_topic>/config` senza retain. Vedi [ADR-0006](decisions/0006-topic-retained.md). | [MQTT comandi](firmware/mqtt-comandi.md), [MQTT configurazione](firmware/mqtt-configurazione.md) | Produzione |
| Q-16 | Cambio di `base_topic` e LWT: il LWT è registrato alla connessione sul vecchio `status`. **Proposta:** il cambio avviene solo via USB e richiede un riavvio. Prima del riavvio, se connesso, il nodo cancella i propri retained sul vecchio topic (payload vuoto con retain) e chiude la connessione in modo pulito, così il broker non pubblica il LWT. Alla nuova connessione registra il LWT sul nuovo `status`. Vedi [ADR-0006](decisions/0006-topic-retained.md). | [MQTT configurazione](firmware/mqtt-configurazione.md), [MQTT telemetria](firmware/mqtt-telemetria.md) | Produzione |
| Q-17 | `ha_discovery` portato a `false` via `set`: cosa succede ai topic di discovery? **Proposta:** il nodo cancella i propri topic di discovery (payload vuoto con retain), così Home Assistant rimuove le entità. Vedi [ADR-0006](decisions/0006-topic-retained.md). | [Home Assistant discovery](firmware/home-assistant-discovery.md), [MQTT configurazione](firmware/mqtt-configurazione.md) | Produzione |
| Q-18 | QoS dei topic di discovery HA: non definita. **Proposta:** QoS 1 con retain, come `status`. | [Home Assistant discovery](firmware/home-assistant-discovery.md), [MQTT telemetria](firmware/mqtt-telemetria.md) | Produzione |

## Chiuse

| ID | Domanda | Risposta | Pagine |
| :--- | :--- | :--- | :--- |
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
