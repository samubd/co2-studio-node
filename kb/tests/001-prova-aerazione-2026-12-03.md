---
titolo: Prova informale di aerazione e riferimento di temperatura (spec 001, 2026-12-03)
tag: [test, spec-001, scd41, co2, temperatura]
fonti: [data/001-aerazione-2026-12-03.csv, 001-hil-report-2026-12-03.md]
aggiornato: 2026-12-03
stato: verificato
---

# Prova informale di aerazione (2026-12-03)

Prova fuori dai requisiti della spec 001, fatta con l'utente subito dopo la prova del respiro (fase B,
[report HIL](001-hil-report-2026-12-03.md)). Scopo: vedere quanto scende la CO₂ con aria esterna e confrontare la
temperatura con un riferimento. Nessuna scrittura in EEPROM, nessuna calibrazione.

## Procedura

- Misura periodic (5 s) con uno script temporaneo (`scd stop`, `scd start periodic`, `scd watch 1` in ciclo; porta
  aperta con `tools/hil/serial_console.py`). Dati: [CSV](data/001-aerazione-2026-12-03.csv) (`ora, t_s, co2_ppm,
  temp_c, rh_pct, discarded`).
- 13:15:39 avvio con finestra aperta; l'utente ha chiuso alle ~13:19 per il freddo: prova interrotta dopo 200 s.

## Risultati

| Ora | CO₂ (ppm) | T (°C) | RH (%) |
| :--- | ---: | ---: | ---: |
| 13:15:43 | 1771 | 15,4 | 49,0 |
| 13:17:07 | 1749 | 13,8 | 55,8 |
| 13:17:35 | 1289 | 12,4 | 55,4 |
| 13:18:03 | 953 | 10,2 | 57,4 |
| 13:18:31 | 747 | 9,2 | 58,8 |
| 13:18:55 | 618 | 8,7 | 59,5 |

- Per ~90 s la CO₂ resta ferma (~1770 ppm), poi scende rapidamente: −1150 ppm in 110 s.
- Alla chiusura la CO₂ **stava ancora scendendo** (618 ppm): il plateau dell'aria esterna (~420–430 ppm) non è stato
  raggiunto, quindi la prova **non dice** se il sensore ha un offset di calibrazione. Per la FRC della fase E serve
  un'esposizione più lunga, fino a letture stabili (≥ 3 min sullo stesso valore).
- Nessun errore I2C durante la prova.

## Temperatura: riferimento dell'utente

L'utente ha letto **16,7 °C** nello studio (strumento di riferimento non specificato). Confronto:

| Condizione | T letta (offset di fabbrica 4 °C) |
| :--- | :--- |
| Sensore caldo, dopo molti minuti in periodic (fase B, 13:09) | 16,2…18,0 °C, media **17,0** |
| Subito dopo l'avvio da idle (T2, fase B delle 12:08) | ~14 °C |
| Low power, dopo periodic | da 15,9 a 11,9 °C in 2,5 min |

Quindi l'offset di 4 °C è adeguato **a regime in periodic** su questo modulo; nei primi minuti dopo l'avvio e in
low power la temperatura letta è più bassa (meno autoriscaldamento). Vedi
[compensazione temperatura](../scd41/compensazione-temperatura-e-pressione.md).
