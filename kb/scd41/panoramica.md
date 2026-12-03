---
titolo: SCD41 — panoramica e principio di funzionamento
tag: [scd41, panoramica]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.1]
aggiornato: 2026-12-03
stato: bozza
---

# SCD41 — panoramica e principio di funzionamento

## Principio di funzionamento

L'SCD41 di Sensirion misura la CO₂ con tecnologia **fotoacustica NDIR (PASens®)**:

- emettitore IR a banda stretta (~4,26 µm);
- microfono MEMS integrato.

Il sensore include anche un sensore di temperatura e umidità (**CMOSens®**, famiglia SHT4x), usato
internamente per la compensazione della misura di CO₂.

## Mappa delle pagine

| Pagina | Contenuto |
| :--- | :--- |
| [Specifiche metrologiche](specifiche-metrologiche.md) | Range, accuratezza, tempi di risposta, T/RH, vita utile |
| [Interfaccia I2C](interfaccia-i2c.md) | Indirizzo, frequenza, word da 16 bit |
| [CRC-8](crc8.md) | Checksum su ogni word |
| [Alimentazione e consumi](alimentazione-e-consumi.md) | Tensioni, picco di corrente, consumi medi, disaccoppiamento |
| [Modalità di misura](modalita-di-misura.md) | Periodic, low power, single shot |
| [Calibrazione ASC](calibrazione-asc.md) | Auto-calibrazione automatica |
| [Forced Recalibration](forced-recalibration.md) | Calibrazione manuale (FRC) |
| [Compensazione temperatura e pressione](compensazione-temperatura-e-pressione.md) | Offset, altitudine, pressione ambiente |
| [EEPROM e persistenza](eeprom-e-persistenza.md) | `persist_settings`, `reinit`, factory reset |
| [Power management](power-management.md) | `power_down` / `wake_up` |
| [Catalogo comandi](comandi.md) | Tutti i comandi, con codici hex e attese del driver |
| [Conversioni](conversioni.md) | Formule raw → unità e range dei parametri |
| [Libreria Arduino](libreria-arduino.md) | Libreria Sensirion: metodi e mappatura sui comandi |

## Vedi anche

- [Specifiche metrologiche](specifiche-metrologiche.md)
- [Catalogo comandi](comandi.md)
- [Conversioni](conversioni.md)
- [Libreria Arduino](libreria-arduino.md)
- [Hardware: Wemos S2 mini](../hardware/wemos-s2-mini.md)
- [Principi architetturali del firmware](../firmware/principi-architetturali.md)
