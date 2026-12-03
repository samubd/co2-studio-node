---
titolo: Firmware — Wi-Fi e provisioning
tag: [firmware, wifi, provisioning]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.3, decisions/0003-configurazione-v1-senza-web-ui.md, ../../firmware/components/netmgr/netmgr.c, ../../firmware/components/netmgr/backoff.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Firmware — Wi-Fi e provisioning

## Provisioning v1 (via USB)

In v1 le credenziali Wi-Fi si caricano da PC via USB: [provisioning via USB](provisioning-usb.md)
([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)). Senza credenziali la board resta in
`UNPROVISIONED` ([macchina a stati](macchina-a-stati.md)).

**Rimandati alla v2:** SoftAP `CO2-Studio-Setup-XXXX`, DNS captive portal, Web UI su `192.168.4.1` e il
timeout di 10 min dell'`AP_CONFIG_MODE` (specifica §4.3).

## Connessione e riconnessione (componente `netmgr`, spec 002 T4)

`netmgr_start()` legge `wifi.ssid/password`, imposta l'hostname (`net.hostname`, `esp_netif_set_hostname`), l'IP
statico se `net.ip` è valorizzato (`net.ip/netmask/gateway/dns`, altrimenti DHCP), avvia la STA e tenta **subito**.
Dopo ogni fallimento o caduta riprova col *backoff* **infinito**, senza ripiego su AP, **senza riavviare**; il ritardo
viene da `backoff_delay_s(fallimenti)` (puro, testato sul PC) e si azzera quando arriva l'IP:

| Fallimenti consecutivi | Attesa prima del tentativo successivo |
| :--- | :--- |
| 1 | 5 s |
| 2 | 10 s |
| 3 | 30 s |
| 4 e oltre | 60 s |

Eventi nel [log](logging.md): `wifi: disconnesso <motivo>` (`assoc_leave`, `auth_fail`, `no_ap_found`,
`handshake_timeout`, `beacon_timeout`, altrimenti `codice_<n>`), `wifi: tentativo <n> fra <s> s` (quando si programma il
successivo; `n` = numero del tentativo che partirà, il primo è quello immediato), `wifi: ip <ip>`. Contatore
`wifi_reconnects` in `status`: ripristini del collegamento dopo il primo IP dall'avvio. Il Wi-Fi è senza risparmio
energetico (`WIFI_PS_NONE`: la board è alimentata da USB) e le credenziali non sono nel log. La callback verso `main`
scatta solo all'ottenimento dell'IP e alla caduta di un collegamento attivo (non a ogni tentativo fallito):
[macchina a stati](macchina-a-stati.md).

`debug wifi_drop` (con `CONFIG_NODE_DEBUG_CMDS`): `esp_wifi_disconnect()`; risponde `OK` dopo che l'evento è stato gestito,
quindi subito dopo lo stato è già `wifi_connecting`; la riconnessione segue il backoff normale (il primo tentativo
dopo 5 s). Il comando passa dall'estensione di `debug` di `measure` (`measure_cli_set_debug_ext`).

## mDNS

`espressif/mdns` (component manager, `firmware/node/main/idf_component.yml`, versione `^1.4.0`; in IDF 6 non è più nel
core). Parte all'ottenimento dell'IP con `mdns_hostname_set(net.hostname)`: `<hostname>.local` risponde al ping da
Windows. `CONFIG_MDNS_ENABLE_CONSOLE_CLI=n` (i comandi `esp_console` del componente non servono).
Il componente `netmgr` richiede `mdns` solo su board: sul PC (target linux) il suo `CMakeLists.txt` usa
`IDF_TARGET` (i `CONFIG_*` non esistono ancora nella prima scansione dei requisiti e `mdns` non c'è su linux).

## Verifiche sulla board (T4, 2026-12-03)

- Provisioning con `provision.py` da `unprovisioned`: Wi-Fi avviato senza riavvio, `running` in 1,4–17 s, `status` con
  IP e RSSI (da -48 a -80 dBm: il segnale è debole), `ping <hostname>.local` risponde (2/2, ~190 ms).
- `debug wifi_drop` ×5: stato `wifi_connecting` già alla prima lettura dopo l'`OK`, `running` dopo 7,2 / 7,1 / 7,2 / 21,4
  / 27,5 s, `wifi_reconnects` 0 → 5. I tempi lunghi sono tentativi che falliscono con `handshake_timeout` o `auth_expire`
  (AP lontano) e il backoff che li riprova.
- Password errata (esadecimale casuale via `config setx` + `save`): riavvio, 29 letture su 58 s tutte `wifi_connecting`,
  nel log `wifi: tentativo 2 fra 5 s`, `3 fra 10 s`, `4 fra 30 s`; ripristino con `provision.py` → `running`.
- IP statico: codice scritto, **non provato** sulla board (nessuna rete di prova).

- Scelta dell'AP: `scan_method = WIFI_ALL_CHANNEL_SCAN` e `sort_method = WIFI_CONNECT_AP_BY_SIGNAL` (più AP con lo stesso SSID); RSSI -44…-46 dBm su 5 avvii, vedi [Wi-Fi debole con mesh](../troubleshooting/wifi-ap-lontano-con-mesh.md).

## Vedi anche

- [Provisioning via USB](provisioning-usb.md)
- [Macchina a stati](macchina-a-stati.md)
- [Sicurezza](sicurezza.md)
- [Web UI (rimandata alla v2)](web-ui.md)
