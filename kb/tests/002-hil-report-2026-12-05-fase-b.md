---
titolo: Report HIL spec 002 del 2026-12-05 — fase B (pulsante e LED)
tag: [test, spec-002, hil, nodo-base, pulsante, led]
fonti: [../../tools/hil/hil_002.py, ../../specs/002-nodo-base/requirements.md, ../firmware/test-hil-002.md, ../firmware/led-e-pulsante.md]
aggiornato: 2026-12-05
stato: verificato
---

# Report HIL spec 002 — fase B (2026-12-05)

Task T7: fase B di `tools/hil/hil_002.py` eseguita dall'utente nel proprio terminale (lo script dà le istruzioni in
tempo reale con righe `>>> ... <<<`), firmware del commit `27c967f` (`0.1.0`), `device_id` `co2-d7b778`. Le
osservazioni del LED (MANUAL) sono state confermate a voce dall'utente. Script e soglie:
[test HIL spec 002](../firmware/test-hil-002.md).

## Esecuzioni

1. **19:07, fase B completa:** `python -P tools/hil/hil_002.py --phases B --interactive`. Passi: partenza, BOOT 2 s,
   BOOT 17 s, LED running, LED fault, sensore scollegato (facoltativo, non eseguito), LED wifi_connecting, BOOT 7 s e LED.
   Falliti due controlli del pulsante, entrambi da rivedere nello script (vedi sotto).
2. **19:21, ripetizione dei soli passi del pulsante** dopo la correzione dello script (commit `085a82c`):
   `--phases B --interactive --steps "BOOT 17 s,BOOT 7 s e LED"`.

## Esiti per requisito

| Requisito | Esito | Evidenza |
| :--- | :---: | :--- |
| REQ-002-13 | PASS | **2 s** (es. 1): nessun evento `pulsante:`, stato invariato, nessun riavvio. **17 s** (es. 2): `pulsante: attesa reset` a t=623817 ms e `pulsante: annullato` a t=633837 ms (10,0 s dopo, cioè a 5 e 15 s di pressione), nessun `reset config`, `state=running`. **7 s** (es. 2): `pulsante: reset config`, riavvio, `state=unprovisioned`. Il ripristino automatico con `provision.py` dopo il reset è fallito una volta (vedi incidente), poi riuscito |
| REQ-002-14 | PASS | 5 osservazioni confermate dall'utente (es. 1): RUNNING spento con lampo di 50 ms ogni 10 s; sensore in FAULT 3 lampi brevi ogni 2 s; WIFI_CONNECTING 1 Hz; BOOT ≥ 5 s lampeggio veloce 10 Hz; UNPROVISIONED 2 lampi brevi ogni 2 s. Es. 2: lampeggio veloce e UNPROVISIONED di nuovo confermati |
| REQ-002-10 | — | Scollegamento del cavo del sensore (facoltativo) non eseguito; il requisito è già PASS in fase A con `debug sensor_fail` |

## Controlli falliti nella prima esecuzione (difetti dello script, corretti)

- **BOOT 17 s, dettaglio `[]`:** nessun evento `pulsante:` nel log dopo t0. Il firmware è corretto (vedi la ripetizione):
  con ogni probabilità il pulsante è stato premuto meno di 5 s o fuori tempo. Lo script ora stampa sempre gli eventi
  visti, con la durata, e il prompt dice "0/BOOT (non RST), conta fino a 17 s".
- **BOOT 7 s:** il reset è avvenuto, ma lo script cercava l'evento `pulsante: reset config` con poll di 1 s: il
  firmware riavvia ~300 ms dopo l'evento, il nuovo log riparte con t_ms piccoli e la porta USB non sparisce
  (persistenza USB). Ora il reset si riconosce dall'evento, da `uptime_s` che torna indietro o dal passaggio a
  `unprovisioned`.

## Incidente: download mode durante il ripristino (es. 2)

Dopo il reset da BOOT 7 s lo script ha lanciato `provision.py`: `ping` e 5 comandi OK, poi nessuna risposta su
`config set sensor.temp_offset_c`. Il recupero con `reboot` alla cieca non è servito: la board era in **download
mode** (ROM). Recupero: `python -m esptool --chip esp32s2 -p COM58 --after hard-reset chip-id`, poi `reboot` alla
cieca (console muta dopo il riavvio senza host), poi `provision.py` → 13/13 OK, `running`, RSSI -55 dBm.

Causa non determinata (il log in RAM si perde al riavvio). Ipotesi: la sequenza di chiusura e riapertura della porta
fra `hil_002.py` e `provision.py` subito dopo il riavvio, come negli altri casi di console muta
([resilienza](../firmware/resilienza.md)). Osservato una volta su almeno 6 provisioning riusciti (T4, T6, T7).

## Vedi anche

- [Report della fase A (T6)](002-hil-report-2026-12-03.md)
- [LED e pulsante](../firmware/led-e-pulsante.md)
- [Esiti dei test della spec 002](002-nodo-base.md)
