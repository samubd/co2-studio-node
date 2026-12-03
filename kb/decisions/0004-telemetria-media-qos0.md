---
titolo: ADR-0004 — Telemetria v1 (media su 5 minuti, QoS 0, nessun retain) e modalità di misura
tag: [decisione, firmware, mqtt, telemetria, scd41]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §1, §2.3, §4.4, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.5]
aggiornato: 2026-12-03
stato: bozza
---

# ADR-0004 — Telemetria v1 e modalità di misura

- **Stato della decisione:** accettata (utente, 2026-12-03); chiude Q-03, Q-04, Q-09.
- **Modifica la specifica:** §4.4 (payload e QoS della telemetria), §4.5 (flag *Retain telemetry*).

## Decisione

### Modalità di misura (Q-03)

- In v1 si usano solo **periodic (5 s)** e **low power periodic (30 s)**. Default: **low power**.
- Il **single shot** non serve alla v1: va nel [backlog](../../specs/backlog.md) insieme al suo sviluppo nella libreria.
- La cadenza low power è **fissa a 30 s** (decisa dal sensore). Leggere ogni 60 s significherebbe scartare un campione
  su due senza risparmiare energia, perché il sensore misura comunque ogni 30 s: si usano **tutte** le letture.

### Pubblicazione (Q-04)

- Ogni `publish_interval_s` (default **300 s**) si pubblica la **media** delle letture valide raccolte nel periodo:
  con low power sono 10 letture, con periodic 60.
- Sono escluse dalla media la prima lettura dopo ogni avvio della misura e le letture con errore (CRC/NACK).
- Se nel periodo non c'è nessuna lettura valida, non si pubblica nulla e si registra un evento nel log.
- `publish_interval_s` deve essere un multiplo della cadenza del sensore (30 s o 5 s); range e validazione nella spec di produzione.

Payload su `<base_topic>/telemetry`:

```json
{
  "co2_ppm": 742,
  "temperature_c": 22.4,
  "humidity_rh": 48.2,
  "samples": 10,
  "rssi_dbm": -58,
  "uptime_s": 86420
}
```

`samples` è il numero di letture usate per la media.

### QoS e retain (Q-09)

- Telemetria con **QoS 0** e **senza retain**: siamo in LAN, e i messaggi retained appesantiscono il broker e
  restano "orfani" quando il nodo cambia topic.
- La chiave `retain_telemetry` di `<base_topic>/set` (ADR-0003) e il flag della specifica **sono eliminati**.

## Conseguenze

- La specifica (§1) chiedeva di pubblicare "i soli dati nativi": la media è un'aggregazione dei dati nativi, non
  logica decisionale. Soglie e automazioni restano al supervisore.
- La reattività percepita dal supervisore è fino a 5 minuti, più il τ63 del sensore (60 s per la CO₂): adeguata per
  il ricambio d'aria in uno studio.
- La gestione dei topic che restano retained (`status` con LWT, discovery di Home Assistant, `config`) va decisa a parte.

## Vedi anche

- [MQTT telemetria](../firmware/mqtt-telemetria.md)
- [MQTT configurazione](../firmware/mqtt-configurazione.md)
- [Modalità di misura](../scd41/modalita-di-misura.md)
- [ADR-0003 — Configurazione v1](0003-configurazione-v1-senza-web-ui.md)
