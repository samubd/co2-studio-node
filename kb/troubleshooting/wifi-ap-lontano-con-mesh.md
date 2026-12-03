---
titolo: Wi-Fi debole con più AP sullo stesso SSID (mesh o ripetitore)
tag: [troubleshooting, wifi, netmgr, rssi, mesh]
fonti: [../../firmware/components/netmgr/netmgr.c, ../firmware/wifi-e-provisioning.md, ../tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Wi-Fi debole con più AP sullo stesso SSID

## Sintomo

In T4 (spec 002) la board, a ~2 m dal router, riportava in `status` un RSSI molto variabile da un avvio all'altro:
da -48 dBm a -80/-84 dBm. Con il segnale basso comparivano connessioni fallite (`handshake_timeout`,
`auth_expire`) e tempi di riconnessione lunghi (21–27 s invece di ~7 s).

## Causa

Nella LAN di prova lo stesso SSID è servito da più AP: il router vicino e un AP lontano (dall'altra parte del
giardino). `netmgr` configurava `wifi_config_t` senza `scan_method` né `sort_method`, quindi con i valori
predefiniti di ESP-IDF: `WIFI_FAST_SCAN`. Con la scansione veloce la stazione si collega al **primo** AP trovato con
quell'SSID, scorrendo i canali in ordine, e non al più forte. L'AP scelto dipende quindi dai canali e dal momento.

## Rimedio

```c
wc.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;      /* scandisce tutti i canali */
wc.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;  /* sceglie l'AP con l'RSSI più alto */
```

Costo: circa 1 s in più per connessione. Limite: una volta collegata la stazione non passa da sola a un AP migliore
(lo fa alla riconnessione successiva); per un nodo fisso è accettabile. Nessuna soglia minima di RSSI: se l'AP
lontano è l'unico disponibile, deve poterlo usare.

## Verifica

Applicato il rimedio in `netmgr.c` (`esp_wifi_set_config` è chiamato una sola volta in `netmgr_start`; le riconnessioni
del backoff riusano la stessa configurazione, quindi vale anche per loro). Provato sulla board (2026-12-03): 5 riavvii
consecutivi con `reboot`, a `running` due letture di `rssi_dbm` da `status` a 4 s di distanza.

| Riavvio | Boot → `running` (uptime_s) | RSSI (dBm) |
| :--- | :--- | :--- |
| 1 | 9 s | -44, -46 |
| 2 | 9 s | -45, -46 |
| 3 | 9 s | -45, -45 |
| 4 | 9 s | -45, -46 |
| 5 | 9 s | -46, -45 |

RSSI stabile tra -44 e -46 dBm (prima, in T4: da -48 a -84 dBm) e tempo a `running` costante (~9 s, contro 7 s o
21-27 s con segnale basso). Esito: l'AP vicino viene scelto a ogni avvio.

## Vedi anche

- [Wi-Fi e provisioning](../firmware/wifi-e-provisioning.md)
