---
titolo: Firmware — configurazione dei parametri via MQTT
tag: [firmware, mqtt, configurazione, spec-003, cjson]
fonti: [decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0004-telemetria-media-qos0.md, decisions/0005-calibrazione-e-reset.md, decisions/0006-topic-retained.md, ../specs/003-mqtt/design.md, ../firmware/components/mqttnode/include/mqttnode.h, tests/003-mqtt.md]
aggiornato: 2026-12-05
stato: verificato
---

# Firmware — configurazione dei parametri via MQTT

In v1 i parametri si cambiano via MQTT ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)), non dalla
Web UI. La logica pura sta nel componente `firmware/components/mqttnode/` (spec 003 T1, testata sul PC: 28 test in
`test_mqttnode.c`); client MQTT, LWT e pubblicazioni sono in T2 ([telemetria](mqtt-telemetria.md), [comandi](mqtt-comandi.md)).

## Topic

`<base>` = `mqtt.base_topic` (default `co2/<device_id>`, max 64 caratteri). Tutti i topic si costruiscono con
`mqttnode_topic_*`; se il buffer è piccolo o `base`/`device_id` sono vuoti o troppo lunghi restituiscono -1 e una
stringa vuota (mai un topic troncato). Buffer consigliato `MQTTNODE_TOPIC_MAX` = 128.

| Topic | Dir. | QoS | Retain | Contenuto |
| :--- | :---: | :---: | :---: | :--- |
| `<base>/status` | out | 1 | sì | `online` / LWT `offline` |
| `<base>/telemetry` | out | 0 | no | JSON ([ADR-0004](../decisions/0004-telemetria-media-qos0.md)) |
| `<base>/config` | out | 1 | no | configurazione senza segreti ([ADR-0006](../decisions/0006-topic-retained.md)) |
| `<base>/set` → `<base>/set/result` | in → out | 1 | no | JSON chiavi → `{"ok":...}` |
| `<base>/cmd/<nome>` → `.../result` | in → out | 1 | no | nomi: `ambient_pressure`, `frc`, `reboot`, `ota`, `sensor_factory_reset`, `get_config` |
| `homeassistant/sensor/<device_id>/{co2,temperature,humidity}/config` | out | 1 | sì | discovery ([HA](home-assistant-discovery.md)) |

`mqttnode_topic_classify(base, topic, len)` riconosce solo i topic **in ingresso** (`<base>/set`, `<base>/cmd/<nome>`):
`set/result`, `cmd/<nome>/result` e il resto sono `UNKNOWN` (nessun anello fra uscite ed ingressi). Il topic può non
essere NUL-terminato, come in esp-mqtt.

## Chiavi di `set` (D4)

Solo i nomi brevi; tutto o niente su una copia, con `cfg_schema_set` per chiave e `cfg_schema_validate` alla fine.

| Chiave JSON | Tipo JSON | Chiave di configurazione | Range |
| :--- | :--- | :--- | :--- |
| `measure_mode` | stringa `periodic`/`low_power` | `sensor.measure_mode` | default `low_power` |
| `temp_offset_c` | numero | `sensor.temp_offset_c` | 0–20 °C |
| `altitude_m` | intero | `sensor.altitude_m` | 0–3000 |
| `asc_enabled` | bool | `sensor.asc_enabled` | |
| `asc_target_ppm` | intero | `sensor.asc_target_ppm` | 400–1000 |
| `publish_interval_s` | intero | `telemetry.publish_interval_s` | 30–3600; multiplo di 30 (low power) o 5 (periodic) |
| `ha_discovery` | bool | `ha.discovery` | |

`mqttnode_set_apply(cur, json, len, &out, &changed_groups, &err)`: con `true`, `out` è la nuova configurazione e
`changed_groups` la maschera `CFG_GROUP_*` per il `save` della parte su board (0 se nulla cambia); con `false` nulla
cambia. I periodi ASC, `retain_telemetry` e le chiavi con il prefisso di sezione (`sensor.altitude_m`) non sono ammessi.

## Codici d'errore (stabili, senza spazi)

Finiscono in `{"ok":false,"error":"<codice>"}` su `set/result` e `cmd/<nome>/result`.

| Codice | Quando |
| :--- | :--- |
| `invalid_json` | payload vuoto, non JSON, testo dopo il JSON, o annidamento oltre `MQTTNODE_JSON_MAX_DEPTH` (4) |
| `too_long` | payload oltre 1024 byte; URL OTA oltre 255 caratteri o buffer del chiamante piccolo |
| `not_an_object` | JSON valido ma non un oggetto |
| `empty` | `set` con oggetto senza chiavi |
| `network_key_forbidden` | chiave `wifi.*`, `net.*`, `mqtt.*` (solo da USB) |
| `unknown_key` | qualsiasi altra chiave |
| `invalid_type` | tipo JSON sbagliato (stringa o bool al posto di numero, numero al posto di bool, FRC non intero) |
| `invalid_value`, `out_of_range` | da `cfg_schema_set` (non intero, negativo, fuori range, modalità ignota) |
| `interval_not_multiple_of_30` / `_5`, altri | da `cfg_schema_validate` (vincoli fra chiavi) |
| `missing_field` | comando senza `target_ppm` o `url` |
| `confirm_required` | `sensor_factory_reset` senza `{"confirm":true}` (anche payload vuoto) |
| `invalid_url` | OTA senza `http://`/`https://` minuscolo, host vuoto, spazi o caratteri di controllo |

## Limite di annidamento (sicurezza)

Prima di ogni chiamata a cJSON, `mqttnode_json_depth_ok` scandisce il payload una volta e conta la profondità di `[` e
`{` **fuori dalle stringhe** (gestendo `\"` e `\` dentro le stringhe). Oltre 4 livelli: `invalid_json`, cJSON non viene
chiamato. Motivo: il limite predefinito di cJSON è 1000 livelli e un payload di ~1 KB fatto di `[[[[...` farebbe
esplodere lo stack del task di esp-mqtt (pochi KB), permettendo a chiunque nella LAN di riavviare il nodo a ripetizione.
I nostri payload sono oggetti piatti. La funzione è usata nell'unico punto di parsing (`mqttnode_parse_payload`), quindi
vale per `set` e per tutti i comandi. Test: profondità 500, oggetto piatto, parentesi dentro una stringa, profondità
esattamente 4 (ok) e 5 (rifiutata).

## Payload dei comandi (solo validazione)

| Comando | Payload | Funzione |
| :--- | :--- | :--- |
| `ambient_pressure` | numero in hPa, 700–1200 (arrotondato) | `mqttnode_parse_ambient_pressure` |
| `frc` | `{"target_ppm": 400..2000}` intero | `mqttnode_parse_frc` |
| `sensor_factory_reset` | `{"confirm":true}` obbligatorio | `mqttnode_parse_sensor_factory_reset` |
| `ota` | `{"url":"http(s)://host/..."}` max 255 caratteri | `mqttnode_parse_ota` |

## JSON in uscita (valori finti)

```json
{"co2_ppm":742,"temperature_c":22.4,"humidity_rh":48.2,"samples":10,"rssi_dbm":-58,"uptime_s":86420}
```

CO₂ al ppm intero, temperatura e umidità al decimo. **`config`** (`mqttnode_json_config`):

```json
{"device_id":"co2-a1b2c3","hostname":"co2-a1b2c3","base_topic":"co2/co2-a1b2c3","measure_mode":"low_power",
 "temp_offset_c":4,"altitude_m":0,"asc_enabled":true,"asc_target_ppm":420,"asc_initial_period_h":44,
 "asc_standard_period_h":156,"publish_interval_s":300,"ha_discovery":false}
```

Scelta sui segreti: nessuna password, ma neppure SSID, host e utente MQTT e IP statico: il payload viaggia sul broker
(anche senza retain) e quei dati non servono a chi osserva la configurazione. Le chiavi di `set` tornano con gli stessi
nomi e tipi (un test rimanda la config a `set` senza cambiare nulla); `device_id`, `hostname`, `base_topic` e i periodi
ASC sono sola lettura. Esiti: `{"ok":true}`, `{"ok":true,"correction_ppm":-12}`, `{"ok":false,"error":"out_of_range"}`.

**Discovery** (`mqttnode_json_discovery`, uno per sensore; la versione del firmware è un argomento): `name`
(`CO2`/`Temperature`/`Humidity`), `has_entity_name`, `unique_id` `<device_id>_<sensore>`, `state_topic`
`<base>/telemetry`, `value_template` `{{ value_json.co2_ppm }}` (o `temperature_c`, `humidity_rh`),
`availability_topic` `<base>/status` con `online`/`offline`, `device_class` (`carbon_dioxide`, `temperature`,
`humidity`), `unit_of_measurement` (`ppm`, `°C`, `%`), `state_class` `measurement` e `device` con `identifiers`
`[device_id]`, `name`, `model` `SCD41 + S2 mini`, `sw_version`. Buffer consigliati: `MQTTNODE_JSON_MAX` 512,
`MQTTNODE_DISCOVERY_MAX` 768; se non ci stanno le funzioni restituiscono -1 e un buffer vuoto.

## cJSON (D2)

In ESP-IDF 6.1.1 non c'è più nel core (`components/` non ha `json`): si usa `espressif/cjson` 1.7.19 dal component
manager, dichiarato in `firmware/components/mqttnode/idf_component.yml`. Funziona per la board (verificato con una
build di `firmware/node` per esp32s2, poi annullata: la inclusione definitiva è di T2) e per il target linux di
`test_host`. I payload in ingresso (non NUL-terminati) si copiano in un buffer con NUL prima del parsing.

## Cosa non si cambia via MQTT

Credenziali Wi-Fi e MQTT, rete e `base_topic` (solo via USB, [provisioning](provisioning-usb.md)); factory reset della
configurazione (pulsante o USB). I parametri del sensore stanno in NVS e si riapplicano all'SCD41 a ogni avvio; il
firmware non usa mai `persist_settings` ([EEPROM](../scd41/eeprom-e-persistenza.md)).

## Vedi anche

[MQTT comandi](mqtt-comandi.md), [MQTT telemetria](mqtt-telemetria.md), [Test unitari](test-unitari.md),
[Sicurezza](sicurezza.md)
