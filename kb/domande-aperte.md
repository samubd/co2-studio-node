---
titolo: Domande aperte sulla specifica
tag: [spec, domande]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md]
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
| Q-02 | Wizard FRC: da dove si ricava la "correzione applicata" mostrata all'utente? | [FRC](scd41/forced-recalibration.md), [Web UI](firmware/web-ui.md) | Produzione |
| Q-03 | Il single shot non compare né nella Web UI né nella macchina a stati: è escluso dalla produzione? | [Modalità di misura](scd41/modalita-di-misura.md) | Produzione |
| Q-04 | Che relazione c'è fra l'intervallo di pubblicazione MQTT e la cadenza del sensore (5/30 s)? | [MQTT telemetria](firmware/mqtt-telemetria.md) | Produzione |
| Q-05 | La pressione ambiente si imposta solo via MQTT; la Web UI offre solo l'altitudine. È voluto? | [Compensazione](scd41/compensazione-temperatura-e-pressione.md), [Web UI](firmware/web-ui.md) | Produzione |
| Q-06 | ASC target: il comando `0x243A` esiste nel driver ma non nel datasheet v1.5 (rimosso nella v1.4). Lo si usa o si toglie il campo dalla Web UI? | [Calibrazione ASC](scd41/calibrazione-asc.md), [Web UI](firmware/web-ui.md) | Produzione |
| Q-07 | AP_CONFIG_MODE: cosa succede dopo 10 min senza credenziali in NVS, e dopo i 30 s di connessione falliti? | [Macchina a stati](firmware/macchina-a-stati.md), [Wi-Fi](firmware/wifi-e-provisioning.md) | Produzione |
| Q-08 | ASC "almeno una volta a settimana" contro periodi di 44 h / 156 h (~6,5 giorni): quale vale? | [Calibrazione ASC](scd41/calibrazione-asc.md) | Produzione |
| Q-09 | Telemetria: QoS 0 o 1? Retain di default sì o no (esiste il flag "Retain telemetry")? | [MQTT telemetria](firmware/mqtt-telemetria.md) | Produzione |
| Q-10 | API REST: mancano metodi, parametri e formati di risposta. | [API REST](firmware/api-rest.md) | Produzione |
| Q-12 | Factory reset NVS da pulsante fisico (> 5 s, §4.2): manca il comportamento dettagliato (feedback LED, cosa si cancella). | [Sicurezza](firmware/sicurezza.md) | Produzione |

## Chiuse

| ID | Domanda | Risposta | Pagine |
| :--- | :--- | :--- | :--- |
| Q-11 | Tempo di attesa dopo `reinit` non indicato; 800/1200/20 ms solo nei test. | `reinit`: 30 ms dal driver Sensirion; `wake_up`: 30 ms (la spec dice 20 ms). Confermato dal datasheet v1.5 Tab. 9. | [EEPROM](scd41/eeprom-e-persistenza.md), [Comandi](scd41/comandi.md) |
