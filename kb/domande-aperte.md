---
titolo: Domande aperte sulla specifica
tag: [spec, domande]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md, decisions/0004-telemetria-media-qos0.md]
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
| Q-06 | ASC target: il comando `0x243A` esiste nel driver ma non nel datasheet v1.5 (rimosso nella v1.4). Lo esponiamo come chiave `asc_target_ppm` in `<base_topic>/set` o no? **Spiegazione:** il comando imposta il valore di CO₂ che l'ASC considera "aria fresca" (default 400 ppm). L'aria esterna oggi è ~420–430 ppm, quindi un target di 420 renderebbe l'ASC più accurata. **Verifica:** REQ-001-19 della spec 001 (test ACK + set/get, solo RAM). | [Calibrazione ASC](scd41/calibrazione-asc.md), [MQTT configurazione](firmware/mqtt-configurazione.md) | Produzione |
| Q-08 | ASC "almeno una volta a settimana" contro periodi di 44 h / 156 h (~6,5 giorni): quale vale? **Proposta:** le due indicazioni coincidono: il periodo standard di 156 h (~6,5 giorni) è il "una volta a settimana"; le 44 h valgono solo per la prima calibrazione dopo l'avvio. Tenere l'ASC attiva con i periodi di default; target 420 ppm se il comando è supportato (Q-06). In v1 via MQTT si espone solo `asc_enabled` (più `asc_target_ppm` se supportato); i periodi restano modificabili solo da CLI USB. Se lo studio non vede mai aria esterna per una settimana, disattivare l'ASC e fare FRC periodiche. | [Calibrazione ASC](scd41/calibrazione-asc.md) | Produzione |
| Q-12 | Factory reset NVS da pulsante fisico (> 5 s, §4.2): manca il comportamento dettagliato (feedback LED, cosa si cancella). **Proposta:** pulsante BOOT (GPIO0) premuto a runtime. Dopo 5 s il LED lampeggia veloce ("rilascia per resettare"). Al rilascio fra 5 e 15 s si cancella il namespace di configurazione in NVS (Wi-Fi, MQTT, parametri del sensore), si cancellano i topic retained del nodo se è connesso, e si riavvia in `UNPROVISIONED`. Oltre 15 s l'operazione è annullata (pressione accidentale). Non si cancellano: EEPROM del sensore, firmware, core dump. Pressioni brevi ignorate in v1. Stessa funzione via USB: `config reset --confirm`. Nota: tenendo premuto BOOT mentre si collega la USB la board entra in download mode (comportamento dell'hardware). | [Sicurezza](firmware/sicurezza.md) | Produzione |
| Q-13 | La correzione della FRC sopravvive a un power cycle senza `persist_settings`? Se no, come la conserviamo dato che in produzione non usiamo `persist_settings` (ADR-0003)? Da verificare nel bring-up (REQ-001-15/16). **Spiegazione:** la FRC dice al sensore "adesso la CO₂ vera è X ppm"; il sensore calcola una correzione e la applica a tutte le letture successive. Se la correzione resta solo in RAM, si perde al primo riavvio (es. blackout), perché in produzione non usiamo `persist_settings` (ADR-0003). **Proposta:** se risulta volatile, unica eccezione all'ADR-0003: `persist_settings` subito dopo una FRC riuscita (pochi eventi l'anno, impatto trascurabile sui ~2000 cicli). Verifica: spec 001, fase E. | [FRC](scd41/forced-recalibration.md), [EEPROM](scd41/eeprom-e-persistenza.md) | Spec 001 |
| Q-14 | Topic retained: la telemetria è senza retain (ADR-0004). **Proposta** per gli altri topic: `status` retained (serve all'LWT per segnalare online/offline); discovery di Home Assistant retained (richiesto da HA); `config` non retained, con un comando `cmd/get_config` per richiederla. Quando cambia `base_topic` o si fa il factory reset NVS, il nodo cancella i propri retained (payload vuoto) prima di lasciare il topic. | [MQTT telemetria](firmware/mqtt-telemetria.md), [MQTT configurazione](firmware/mqtt-configurazione.md), [Home Assistant discovery](firmware/home-assistant-discovery.md) | Produzione |

## Chiuse

| ID | Domanda | Risposta | Pagine |
| :--- | :--- | :--- | :--- |
| Q-02 | Wizard FRC: da dove si ricava la "correzione applicata"? | Superata da ADR-0003: Web UI / AP rimandati alla v2. | [FRC](scd41/forced-recalibration.md), [Web UI](firmware/web-ui.md) |
| Q-03 | Il single shot non compare né nella Web UI né nella macchina a stati: è escluso dalla produzione? | Non usato in v1; lo sviluppo è nel backlog B-01 ([backlog](../specs/backlog.md)). Vedi [ADR-0004](decisions/0004-telemetria-media-qos0.md). | [Modalità di misura](scd41/modalita-di-misura.md) |
| Q-04 | Relazione fra intervallo di pubblicazione MQTT e cadenza del sensore (5/30 s)? | Si pubblica ogni 300 s la media delle letture valide del periodo. Vedi [ADR-0004](decisions/0004-telemetria-media-qos0.md). | [MQTT telemetria](firmware/mqtt-telemetria.md) |
| Q-05 | Pressione ambiente solo via MQTT, Web UI solo altitudine: è voluto? | Superata da ADR-0003: Web UI / AP rimandati alla v2; ora la pressione solo via MQTT è coerente. | [Compensazione](scd41/compensazione-temperatura-e-pressione.md), [MQTT comandi](firmware/mqtt-comandi.md) |
| Q-07 | AP_CONFIG_MODE: cosa succede dopo 10 min senza credenziali e dopo i 30 s falliti? | Superata da ADR-0003: Web UI / AP rimandati alla v2; stato `UNPROVISIONED` e backoff infinito. | [Macchina a stati](firmware/macchina-a-stati.md) |
| Q-09 | Telemetria: QoS 0 o 1? Retain sì o no? | QoS 0 senza retain. Vedi [ADR-0004](decisions/0004-telemetria-media-qos0.md). | [MQTT telemetria](firmware/mqtt-telemetria.md) |
| Q-10 | API REST: mancano metodi, parametri e formati di risposta. | Superata da ADR-0003: Web UI / AP rimandati alla v2 (API REST inclusa). | [API REST](firmware/api-rest.md) |
| Q-11 | Tempo di attesa dopo `reinit` non indicato; 800/1200/20 ms solo nei test. | `reinit`: 30 ms dal driver Sensirion; `wake_up`: 30 ms (la spec dice 20 ms). Confermato dal datasheet v1.5 Tab. 9. | [EEPROM](scd41/eeprom-e-persistenza.md), [Comandi](scd41/comandi.md) |
