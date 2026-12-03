---
titolo: Configurazione in NVS — chiavi, CLI e blob
tag: [firmware, configurazione, nvs, cli, spec-002]
fonti: [../specs/002-nodo-base/design.md, ../../firmware/components/config/config_schema.c, ../../firmware/components/config/config_store.c, ../../firmware/components/config/config_cli.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Configurazione in NVS

Componente `firmware/components/config/` (T1 della [spec 002](../../specs/002-nodo-base/design.md)). Le chiavi sono
le sezioni di `config.toml` ([provisioning via USB](provisioning-usb.md)).

| File | Contenuto | Sul PC |
| :--- | :--- | :-: |
| `config_schema.c/.h` | struct `node_config_t`, tabella delle chiavi, `set`, `validate`, `format`, diff per gruppi | sì |
| `config_store.c` | NVS, copie corrente e pending, `save` atomico, callback | no |
| `config_cli.c` | comando `config` | no |

## Chiavi

| Chiave | Tipo / range | Default | Gruppo |
| :--- | :--- | :--- | :--- |
| `wifi.ssid`, `wifi.password` (segreto) | testo ≤ 32 / ≤ 64 | vuoto | network |
| `net.hostname` | `[a-z0-9-]`, 1–32 | `device_id` | network |
| `net.ip`, `net.netmask`, `net.gateway`, `net.dns` | IPv4 o vuoto | vuoti | network |
| `mqtt.host`, `mqtt.port` | testo ≤ 64, 1–65535 | vuoto, 1883 | network |
| `mqtt.username`, `mqtt.password` (segreto) | ≤ 32 / ≤ 64 | vuoti | network |
| `mqtt.base_topic` | 1–64, senza `+` `#` | `co2/<device_id>` | network |
| `sensor.measure_mode` | `periodic` / `low_power` | `low_power` | sensor |
| `sensor.temp_offset_c` | 0,0–20,0 | 4,0 | sensor |
| `sensor.altitude_m` | 0–3000 | 0 | sensor |
| `sensor.asc_enabled` | `true`/`false` (anche `1`/`0`) | `true` | sensor |
| `sensor.asc_target_ppm` | 400–1000 | 420 | sensor |
| `sensor.asc_initial_period_h`, `asc_standard_period_h` | multipli di 4, 4–2000 | 44, 156 | sensor |
| `telemetry.publish_interval_s` | 30–3600 | 300 | telemetry |
| `ha.discovery` | `true`/`false` | `false` | ha |

Gruppi (`CFG_GROUP_SENSOR` 1, `TELEMETRY` 2, `NETWORK` 4, `HA` 8) servono ai callback e a `changed=` di `save`.
`config set` valida tipo e range della singola chiave; `config save` valida i vincoli fra chiavi: IP statico
(`net.ip`/`netmask`/`gateway` tutti o nessuno), `publish_interval_s` multiplo di 30 (low power) o di 5 (periodic),
hostname e base topic non vuoti. Le stringhe non ammettono caratteri di controllo.

## CLI

| Comando | Risposta |
| :--- | :--- |
| `config get [chiave]` | righe `chiave=valore` (segreti non vuoti `***`, vuoti `chiave=`); chiave ignota → `ERR 2 unknown_key` |
| `config set <chiave> <valore>` | `OK`; errore → `ERR 2 <motivo>` (`unknown_key`, `invalid_value`, `out_of_range`, `too_long`), nessuna modifica |
| `config setx <chiave> <hex>` | come `set`, con il valore in esadecimale (byte UTF-8): per spazi e caratteri speciali; lo usa `tools/provision.py`. `invalid_hex` se dispari, non esadecimale, > 128 byte o con byte 0 |
| `config save` | `changed=<gruppi separati da virgola o none>`, `OK`; vincoli violati → `ERR 2 <motivo>` (`static_ip_incomplete`, `interval_not_multiple_of_30/5`, …); NVS → `ERR 10 nvs_error` |
| `config discard` | pending = corrente, `OK` |
| `config reset --confirm` | cancella il namespace, `OK`, riavvio dopo 200 ms (`esp_timer`); senza `--confirm` → `ERR 2 confirm_required` |

`set`/`setx` senza valore equivalgono a valore vuoto (cancellano la chiave). `config get` mostra la copia **pending**
(le modifiche non ancora salvate); la copia corrente, quella usata dal firmware, la dà `config_get()`. La riga
massima è 256 caratteri ([CLI](cli-protocollo.md)): `setx` arriva a 128 byte di valore. Nessun valore segreto va nel
log degli eventi né su `ESP_LOG`: `save` scrive solo `config: salvati <gruppi>`.

## NVS: blob e versione

Namespace `cfg`: chiave `blob` = l'intera `node_config_t` (azzerata prima dei default, quindi con padding a zero),
chiave `ver` (u32) = versione dello schema, oggi **1**. Al boot: namespace assente o senza `ver` → default in
silenzio; `ver` diversa, blob di dimensione diversa o che non supera `cfg_schema_validate` → default + evento
`config: default (<motivo>)`. Cambiando la struct (campi, dimensioni) va incrementata `SCHEMA_VERSION` in
`config_store.c`. `save` fa validazione, `nvs_set_blob` + `nvs_set_u32` + `nvs_commit`, poi scambia la copia
corrente: tutto o niente; se i gruppi cambiati sono 0 non scrive.

## API per gli altri moduli

`config_init()` (dopo `nvs_flash_init()`), `config_get(&c)` (copia della corrente, sotto mutex),
`config_device_id()`, `config_is_provisioned()` (`wifi.ssid` non vuoto), `config_register_change_cb(cb, ctx)` (fino
a 4; chiamate dopo un `save` riuscito, nel task della CLI e fuori dal mutex, con la maschera dei gruppi).
Il `device_id` è `co2-` + ultimi 3 byte del MAC Wi-Fi STA, minuscolo (`esp_read_mac`): sulla board di prova
`co2-d7b778`.

## Vedi anche

[Provisioning via USB](provisioning-usb.md), [Logging](logging.md), [CLI](cli-protocollo.md),
[Esiti dei test](../tests/002-nodo-base.md).
