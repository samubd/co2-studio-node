# Knowledge base — convenzioni

Questa KB segue l'approccio **"LLM wiki"**: tante pagine Markdown piccole e collegate fra loro, mantenute
dall'agente, con un indice centrale e un registro cronologico. Lo scopo è poter trovare un dettaglio
leggendo solo `index.md` e una o due pagine mirate, senza aprire documenti lunghi.

## Struttura

| Percorso | Contenuto | Chi lo modifica |
| :--- | :--- | :--- |
| `raw/` | Fonti originali **immutabili**: specifica iniziale, estratti di datasheet, note dell'utente | Solo aggiunte, mai modifiche |
| `index.md` | Catalogo di **tutte** le pagine, una riga di sommario ciascuna | Aggiornato a ogni modifica della KB |
| `log.md` | Registro cronologico append-only: fonti acquisite, decisioni, test, problemi | Solo aggiunte in fondo |
| `hardware/` | Board Wemos S2 mini, cablaggio, alimentazione, pinout, meccanica | |
| `scd41/` | Sensore: comandi I2C, CRC-8, modalità di misura, calibrazione, EEPROM | |
| `firmware/` | Architettura, moduli, macchina a stati, MQTT, Web UI, build e flash | |
| `decisions/` | ADR numerati (`NNNN-titolo.md`): contesto, decisione, conseguenze | |
| `tests/` | Report di test per step/task, con data, procedura, esito ed evidenze (log seriali) | |
| `troubleshooting/` | Un problema per pagina: sintomo, causa, soluzione | |

Le cartelle vengono create quando serve la prima pagina, non prima.

## Regole per le pagine

- **Un argomento per pagina.** Se una pagina supera ~150 righe, va divisa.
- **Nomi file** in kebab-case, in italiano, senza spazi (es. `scd41/forced-recalibration.md`).
- **Intestazione** all'inizio di ogni pagina:

  ```markdown
  ---
  titolo: Forced Recalibration (FRC)
  tag: [scd41, calibrazione]
  fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.4]
  aggiornato: 2026-12-03
  stato: bozza | verificato | obsoleto
  ---
  ```

- **Fonti obbligatorie:** ogni affermazione tecnica rimanda a una fonte (pagina di `raw/`, datasheet,
  report in `tests/`, commit). `stato: verificato` solo se c'è un test che lo conferma.
- **Collegamenti** con link Markdown relativi (`[CRC-8](../scd41/crc8.md)`), così funzionano anche su GitHub.
- **Differenze rispetto alla specifica** (es. ESP32-S3 → ESP32-S2) si segnalano con un blocco
  `> **Delta S2 mini:** ...` nella pagina interessata e si registrano in un ADR.

## Operazioni

1. **Ingest** (nuova fonte): copia la fonte in `raw/` → crea o aggiorna le pagine tematiche →
   aggiorna `index.md` → aggiungi una voce in `log.md`.
2. **Query** (cercare un'informazione): leggi `index.md` → apri solo le pagine pertinenti → se manca
   qualcosa, risali alla fonte in `raw/`.
3. **Documentazione di un passaggio** (dopo ogni task): aggiorna le pagine toccate, aggiungi il report
   in `tests/` e una voce in `log.md`.
4. **Lint** (a fine di ogni step): cerca link rotti, pagine orfane non presenti in `index.md`,
   contraddizioni fra pagine, pagine troppo lunghe e informazioni superate dal codice. La parte meccanica
   (link rotti anche per maiuscole/minuscole, pagine fuori indice, frontmatter, lunghezza) la fa
   `python -P tools/kb_lint.py` (exit 0 = nessun errore); contraddizioni e informazioni superate restano a mano.

## Formato di `log.md`

```markdown
## [AAAA-MM-GG] tipo | titolo
Breve descrizione. Pagine toccate: [..](..), [..](..).
```

Tipi ammessi: `ingest`, `decisione`, `test`, `problema`, `lint`, `spec`.
