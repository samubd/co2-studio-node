---
titolo: ADR-0005 — Calibrazione (ASC, target, FRC) e reset della configurazione
tag: [decisione, firmware, scd41, calibrazione, reset]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4, §4.2, decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# ADR-0005 — Calibrazione e reset della configurazione

- **Stato della decisione:** accettata (utente, 2026-12-03). Chiude Q-08 e Q-12; decide Q-06 e Q-13, verificate nel bring-up del 2026-12-03.
- **Modifica:** [ADR-0003](0003-configurazione-v1-senza-web-ui.md) §4 (eccezione su `persist_settings`); specifica §4.2 (factory reset da pulsante).

## Decisione

### ASC (Q-08)

- ASC **attiva** con i periodi di default: 44 h (prima calibrazione dopo l'avvio) e 156 h (~6,5 giorni, il
  "una volta a settimana" della specifica).
- Via MQTT (`<base_topic>/set`) si espone `asc_enabled`; i periodi si cambiano solo dalla CLI USB.
- Se lo studio non vede aria esterna per una settimana intera: ASC disattivata e FRC periodiche.

### ASC target (Q-06)

- **Se** il test REQ-001-19 conferma che il sensore supporta il comando (0x243A / 0x233F), si aggiunge la chiave
  `asc_target_ppm` a `<base_topic>/set`, con valore di default **420 ppm**.
- Se non è supportato, la chiave non esiste e l'ASC usa il riferimento interno del sensore (400 ppm).
- **Esito (2026-12-03):** supportato (REQ-001-19 PASS, [report](../tests/001-hil-report-2026-12-03.md)): vale il primo caso.

### Persistenza della FRC (Q-13)

- **Se** la fase E del bring-up mostra che la correzione della FRC si perde a un power cycle, il firmware chiama
  `persist_settings` **subito dopo una FRC riuscita**. È l'unica eccezione alla regola "mai `persist_settings`"
  dell'ADR-0003: pochi eventi l'anno, impatto trascurabile sui ~2000 cicli EEPROM.
- Se la correzione è già persistente, nessuna eccezione.
- **Esito (2026-12-03):** persistente (fase E, [report](../tests/001-hil-report-2026-12-03-fase-e.md)): la correzione resta dopo un power cycle senza `persist_settings` e il factory reset la cancella. Vale il secondo caso: **nessuna eccezione**, il firmware non chiama mai `persist_settings` dopo la FRC.

### Reset della configurazione dal pulsante (Q-12)

Pulsante BOOT (GPIO0), premuto **a scheda accesa**:

| Pressione | Effetto |
| :--- | :--- |
| < 5 s | ignorata in v1 |
| ≥ 5 s | il LED lampeggia veloce: "rilascia per resettare" |
| rilascio fra 5 e 15 s | cancellazione del namespace di configurazione in NVS (Wi-Fi, MQTT, parametri del sensore); se connesso, cancellazione dei propri topic retained; riavvio in `UNPROVISIONED` |
| > 15 s | annullato (pressione accidentale), il LED torna normale |

- Non si cancellano: EEPROM del sensore, firmware, core dump.
- Stessa funzione via USB: `config reset --confirm`.
- Tenendo premuto BOOT mentre si collega la USB la board entra in download mode: è il comportamento
  dell'hardware (GPIO0 è un pin di strapping), non del firmware.

## Vedi anche

- [Calibrazione ASC](../scd41/calibrazione-asc.md)
- [Forced recalibration](../scd41/forced-recalibration.md)
- [Sicurezza](../firmware/sicurezza.md)
- [Domande aperte](../domande-aperte.md)
