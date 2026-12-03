---
titolo: Firmware — provisioning via USB (config.toml)
tag: [firmware, provisioning, usb, nvs]
fonti: [decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — provisioning via USB

In v1 la configurazione iniziale si carica da PC via USB, senza Web UI né access point
([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)). Le chiavi e i range sono fissati nella
[spec 002](../../specs/002-nodo-base/design.md) (tabella "Configurazione").

## File di configurazione

- `config.toml` sul PC, **escluso da git** (regola `**/config.toml` in `.gitignore`; il repo è pubblico).
- `config.example.toml` nella radice del repo, con valori finti e commenti. Si copia in `config.toml` e si
  modifica.
- Sulla board non ci sono parser TOML né filesystem.

Le sezioni del TOML sono il **prefisso** delle chiavi: `[net]` contiene `net.hostname`, `net.ip`, ecc.
Esempio (valori finti):

```toml
[wifi]
ssid = "MiaRete"
password = "cambiami"

[net]
# hostname, ip, netmask, gateway, dns: opzionali (default DHCP)

[mqtt]
host = "192.168.1.10"
port = 1883
username = "co2"
password = "cambiami"

[sensor]
measure_mode = "low_power"
temp_offset_c = 4.0
altitude_m = 0
asc_enabled = true

[telemetry]
publish_interval_s = 300

[ha]
discovery = false
```

Chiavi e tipi: `wifi`, `net`, `mqtt`, `sensor`, `telemetry`, `ha` (elenco completo in
[config.example.toml](../../config.example.toml)). Le chiavi assenti dal file non si inviano: la board
mantiene i suoi valori. Sezioni o chiavi sconosciute, o tipo sbagliato, interrompono lo script **prima di
aprire la porta** (exit 2).

## Comando

Dalla radice del repo:

```
python -P tools/provision.py [--config PATH] [--port COMx] [--dry-run] [--no-save]
```

| Opzione | Effetto |
| :--- | :--- |
| `--config PATH` | file TOML (default `config.toml` nella radice) |
| `--port COMx` | porta seriale (default: rilevamento automatico, VID 303A) |
| `--dry-run` | stampa i comandi con i valori riservati mascherati (anche in esadecimale); non apre la porta |
| `--no-save` | non esegue `config save` (le modifiche restano in RAM) |

Exit code: 0 ok, 1 errore della board o della porta, 2 errore del file o degli argomenti.

## Flusso

1. Legge e valida `config.toml` con `tomllib` (Python 3.11 o superiore, solo pyserial come dipendenza).
2. Apre la porta con `serial_console.open_console()` (DTR=1, RTS=0 prima di `open()`), poi `ping`.
3. Per ogni valore invia un comando: `config set <chiave> <valore>` per numeri e booleani (`true`/`false`),
   `config setx <chiave> <hex>` per tutte le stringhe (UTF-8 in esadecimale minuscolo, quindi spazi e
   caratteri speciali passano intatti). Si ferma al primo `ERR` indicando chiave e motivo.
4. `config save`: la board salva tutto in **NVS**. La risposta contiene `changed=<gruppi>` (es.
   `changed=sensor,network` oppure `changed=none`).
5. **Riavvio di rete:** se `changed` contiene `network` (chiavi `wifi.*`, `net.*`, `mqtt.*`), la board si
   riavvia subito dopo l'OK. Lo script chiude la porta, attende che sparisca (se non sparisce entro 3 s
   considera che non si sia riavviata), attende che ricompaia (max 20 s) e riapre con `ping`. Prima di chiudere
   la porta attende 1,5 s dall'`OK` (chiudere prima ammutolisce la console: [resilienza](resilienza.md)). La porta USB
   di solito non sparisce al riavvio.
6. `config get`: stampa le righe `chiave=valore` con i valori riservati come `***`, mascherati **per chiave**.

## Regole

- Le credenziali Wi-Fi e MQTT si modificano **solo da qui** (USB), non via MQTT.
- Lo script **non stampa mai i valori riservati**: `wifi.password`, `mqtt.password`, `wifi.ssid`, `mqtt.host`,
  `mqtt.username`, `net.ip`, `net.gateway`, `net.dns`. Nei comandi (e nel dry-run) appaiono come `***`, anche in
  esadecimale; nelle righe di `config get` il valore non vuoto di quelle chiavi diventa `***` (sostituzione per chiave,
  non per sottostringa). I valori sono inviati alla board normalmente. Se la console resta muta dopo il riavvio lo
  script fallisce: si recupera come in [resilienza](resilienza.md).
- Senza credenziali la board resta in `UNPROVISIONED` ([macchina a stati](macchina-a-stati.md)): LED "da
  configurare", CLI attiva, nessun access point.
- Le credenziali in NVS non sono cifrate in v1: vedi [sicurezza](sicurezza.md).
- Non incollare `config.toml` reali in chat, issue o report: i log di prova non devono contenere segreti.

## Fonti

- [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md), sezione 2.
- [Spec 002, design](../../specs/002-nodo-base/design.md), tabella "Configurazione".

## Vedi anche

- [Wi-Fi e provisioning](wifi-e-provisioning.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [Sicurezza](sicurezza.md)
- [Macchina a stati](macchina-a-stati.md)
- [Console muta e riavvio da RTS](../troubleshooting/console-muta-riavvio-da-rts.md)
