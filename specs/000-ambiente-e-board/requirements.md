# 000 — Ambiente di sviluppo e firmware base sul Wemos S2 mini: requisiti

**Stato:** in attesa di approvazione.
**Fonte:** §3 e §4.1–4.2 della [specifica originale](../../kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md);
target hardware da [ADR-0001](../../kb/decisions/0001-target-wemos-s2-mini.md).

## Obiettivo

Preparare tutto ciò che serve al bring-up del sensore **senza avere ancora il sensore collegato**:
toolchain, progetto firmware, flash e console sulla USB nativa del S2 mini, una CLI seriale di test,
il bus I2C e il calcolo CRC-8 già verificati. Alla fine, collegare l'SCD41 deve essere l'unica novità della spec 001.

## Requisiti

| ID | Requisito | Criterio di accettazione |
| :--- | :--- | :--- |
| REQ-000-01 | Toolchain | PlatformIO Core installato; `pio --version` risponde; la piattaforma per ESP32-S2 è scaricata. |
| REQ-000-02 | Build | Il firmware di test compila per il Wemos S2 mini senza errori, con un solo comando documentato. |
| REQ-000-03 | Flash | Il firmware si carica sulla board via USB nativa con un comando documentato. La procedura manuale di download mode (se necessaria) è documentata nella KB. |
| REQ-000-04 | Console USB | Dopo il flash la CLI risponde sulla porta USB CDC della board senza ricollegare il cavo. |
| REQ-000-05 | Informazioni di sistema | Il comando `info` stampa: versione firmware, modello e revisione del chip, numero di core, flash, PSRAM, MAC, heap libero, motivo dell'ultimo reset. I valori corrispondono alla scheda tecnica della board nella KB. |
| REQ-000-06 | Formato CLI | Una riga per comando; ogni risposta termina con `OK` o `ERR <codice> <messaggio>`; `help` elenca i comandi; un comando sconosciuto dà `ERR`. Il formato è leggibile da uno script. |
| REQ-000-07 | LED | `led on`, `led off`, `led blink` comandano il LED on-board. |
| REQ-000-08 | Pulsante | `button` riporta lo stato del pulsante GPIO0 (premuto / rilasciato). |
| REQ-000-09 | Bus I2C | Il bus si inizializza sui pin scelti nel design a 100 kHz (400 kHz configurabile). `i2c scan` senza dispositivi termina in meno di 2 s con lista vuota, senza blocchi né reset. |
| REQ-000-10 | Test unitari sul PC | La logica indipendente dall'hardware (parser e dispatcher della CLI, formattazione delle risposte) ha test unitari eseguibili sul PC con un solo comando, senza board collegata. |
| REQ-000-11 | Test automatico su hardware | Uno script Python sul PC esegue i controlli di REQ-000-04…09 tramite la CLI e produce un report con esito per requisito. |
| REQ-000-12 | Documentazione | Installazione, build, flash, uso della CLI e report dei test sono documentati in `kb/` (pagine piccole, index e log aggiornati). |

## Fuori ambito

- Qualsiasi comando dell'SCD41 (spec 001).
- Wi-Fi, MQTT, Web UI, OTA (spec successive).

## Verifica umana richiesta

- REQ-000-07 e REQ-000-08 richiedono di guardare il LED e premere il pulsante: lo script chiede conferma all'utente.
- REQ-000-03: se la board non entra da sola in download mode, l'utente deve premere i pulsanti come descritto nella KB.
