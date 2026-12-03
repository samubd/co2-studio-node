# Specifiche di Sistema: Nodo di Telemetria $\text{CO}_2$ (ESP32-S3 + Sensirion SCD41)

## 1. Obiettivo e Filosofia Architetturale

Realizzare un nodo IoT basato su **ESP32-S3** e sensore **Sensirion SCD41** per il monitoraggio continuo della concentrazione di $\text{CO}_2$, temperatura e umidità relativa in uno studio.

* **Principio di separazione delle responsabilità:** Il dispositivo opera esclusivamente come **puro trasduttore di telemetria**. Pubblica sulla LAN (via MQTT) i soli dati nativi forniti dal sensore e la diagnostica minima di rete/sistema.
* **Nessuna logica decisionale a bordo:** Soglie, isteresi e automazioni (es. attivazione del ricambio d'aria) sono demandate interamente al supervisore esterno che aggrega i dati di tutti i sensori presenti nello studio.
* **Gestione locale:** Il dispositivo espone una pagina web di management (100% locale, senza dipendenze esterne) per la configurazione di rete, parametri MQTT, calibrazione del sensore e manutenzione (OTA).

---

## 2. Analisi Tecnica del Sensore Sensirion SCD41

### 2.1 Principio di Funzionamento
L'SCD41 utilizza tecnologia **fotoacustica NDIR (PASens®)** con emettitore IR a banda stretta (~$4.26\ \mu\text{m}$) e microfono MEMS integrato. Include un sensore di temperatura e umidità (**CMOSens®**, famiglia SHT4x) usato internamente per la compensazione della misura di $\text{CO}_2$.

### 2.2 Specifiche Metrologiche ed Elettriche Chiave

| Parametro | Valore (SCD41) | Note di Progetto |
| :--- | :--- | :--- |
| **Range uscita $\text{CO}_2$** | $0 - 40.000\text{ ppm}$ | Range specificato per accuratezza: **$400 - 5.000\text{ ppm}$** |
| **Accuratezza $\text{CO}_2$** | $400-1000\text{ ppm}: \pm(50\text{ ppm} + 2.5\%)$<br>$1001-2000\text{ ppm}: \pm(50\text{ ppm} + 3\%)$<br>$2001-5000\text{ ppm}: \pm(40\text{ ppm} + 5\%)$ | Ripetibilità tipica: $\pm 10\text{ ppm}$ |
| **Tempo di risposta ($\tau_{63\%}$)** | $60\text{ s}$ ($\text{CO}_2$), $90\text{ s}$ (RH), $120\text{ s}$ (T) | Dipende dal design meccanico del contenitore |
| **Temperatura / Umidità** | $-10 \dots +60^\circ\text{C}$ ($\pm 0.8^\circ\text{C}$ typ.)<br>$0 \dots 100\%\text{RH}$ ($\pm 6\%\text{RH}$ typ.) | Richiede compensazione dell'offset termico |
| **Interfaccia** | I2C (max $400\text{ kHz}$), indirizzo fisso **`0x62`** | Checksum **CRC-8** (polinomio `0x31`, init `0xFF`) su ogni word da 16 bit |
| **Alimentazione** | $2.4\text{ V} - 5.5\text{ V}$ (tip. $3.3\text{ V}$) | Compatibile nativamente con GPIO $3.3\text{ V}$ dell'ESP32-S3 |
| **Corrente di picco** | **$\sim 175\text{ mA}$ typ. / $205\text{ mA}$ max @ $3.3\text{ V}$** | **Critico:** picco durante impulso IR; richiede condensatori di disaccoppiamento vicini al chip |
| **Vita utile** | $> 10\text{ anni}$ | Nessuna manutenzione con ASC attivo |

### 2.3 Modalità Operative
1. **Periodic Measurement (Standard):** 1 lettura ogni $5\text{ s}$ ($\sim 15\text{ mA}$ medi @ $3.3\text{ V}$). Maggiore autoriscaldamento interno.
2. **Low Power Periodic Measurement (Scelta di default in produzione):** 1 lettura ogni $30\text{ s}$ ($\sim 3.2\text{ mA}$ medi @ $3.3\text{ V}$). Minimizza l'autoriscaldamento mantenendo pienamente operativo l'algoritmo ASC.
3. **Single-Shot Mode (esclusiva SCD41):** misura su richiesta ($\sim 5\text{ s}$ per $\text{CO}_2$+T+RH, $\sim 50\text{ ms}$ per solo T+RH).

### 2.4 Calibrazione, Compensazione e EEPROM
* **ASC (Automatic Self-Calibration):** Attiva di default. Assume esposizione ad aria fresca ($\sim 400\text{ ppm}$, configurabile) almeno una volta a settimana (periodo iniziale 44 h, standard 156 h).
* **FRC (Forced Recalibration):** Calibrazione manuale rispetto a un riferimento noto (es. $420\text{ ppm}$ all'aperto). Sequenza obbligatoria:
  1. Operare in modalità periodica per almeno **3 minuti** in ambiente stabile.
  2. Inviare `stop_periodic_measurement` e attendere **$500\text{ ms}$**.
  3. Inviare `perform_forced_recalibration(target_ppm)`.
  4. Verificare il valore di ritorno (`0xFFFF` indica fallimento).
* **Temperature Offset:** `set_temperature_offset` (solo in stato *idle*) corregge l'autoriscaldamento/calore dell'elettronica su T e RH.
* **Pressione / Altitudine:** Impostabile staticamente (`set_sensor_altitude` in metri s.l.m., solo in *idle*) oppure dinamicamente (`set_ambient_pressure` in hPa, eseguibile *anche durante le misure periodiche*, sovrascrive l'altitudine).
* **Gestione EEPROM:** I comandi di configurazione modificano solo la RAM volatile. `persist_settings` salva in EEPROM (limite $\sim 2000$ cicli di scrittura). **Vincolo firmware:** non chiamare mai `persist_settings` al boot, ma solo su esplicita modifica utente.
* **Prima lettura:** La prima lettura dopo l'avvio delle misure va sempre scartata (requisito Sensirion).

### 2.5 Vincoli Meccanici e di Posizionamento
* **Disaccoppiamento termico:** Separare fisicamente l'SCD41 dall'ESP32-S3 (camera separata con feritoie di aerazione o breve cavo I2C, sensore posizionato in basso rispetto alla MCU).
* **Posizionamento:** Lontano da bocchette di ventilazione/finestre dirette e ad almeno $1 - 1.5\text{ m}$ dalla scrivania per evitare letture falsate dal respiro diretto.

---

## 3. Step 0: Qualifica Hardware e Test Funzionale Completo (Bring-Up)

Prima di sviluppare il firmware di produzione (Wi-Fi, MQTT, Web UI), realizzare un **firmware minimale di test con interfaccia seriale (CLI)** su ESP32-S3 per verificare l'integrità del sensore e testare l'intero set di comandi I2C, incluse le funzionalità non usate in produzione.

### 3.1 Verifica Elettrica e Bus I2C
* **Scan I2C:** Rilevamento indirizzo `0x62` a $100\text{ kHz}$ (e test opzionale a $400\text{ kHz}$).
* **Integrità CRC-8:** Zero errori tollerati su almeno 50 transazioni consecutive.
* **Stabilità Alimentazione:** Verificare che durante i picchi IR ($\sim 205\text{ mA}$) la tensione VDD non scenda sotto $3.3\text{ V} \pm 5\%$.

### 3.2 Identificazione e Auto-Diagnostica
1. Inviare `stop_periodic_measurement` + attesa $500\text{ ms}$.
2. `get_serial_number`: lettura seriale 48-bit (diverso da `0x000000000000` e `0xFFFFFFFFFFFF`).
3. `perform_self_test` (durata $\sim 10\text{ s}$): il valore di ritorno deve essere esattamente `0x0000`.

### 3.3 Test di Tutte le Modalità di Misura e Coerenza Fisica
Per ogni modalità verificare `get_data_ready_status` e scartare la prima lettura.

| Modalità | Comandi da testare | Criterio di verifica |
| :--- | :--- | :--- |
| **Periodic ($5\text{ s}$)** | `start_periodic_measurement` $\rightarrow$ `read_measurement` | Almeno 10 letture consecutive a cadenza $\sim 5\text{ s}$, valori plausibili e stabili. |
| **Reattività fisica** | *(durante Periodic $5\text{ s}$)* | Espirare a $\sim 20-30\text{ cm}$ dal sensore: rapido aumento di $\text{CO}_2$ ($> 1500\text{ ppm}$) e RH, seguito da rientro verso la baseline in $1-3\text{ min}$. |
| **Low Power ($30\text{ s}$)** | `start_low_power_periodic_measurement` $\rightarrow$ `read_measurement` | Almeno 5 letture consecutive a cadenza $\sim 30\text{ s}$, coerenti con la modalità $5\text{ s}$. |
| **Single-Shot (SCD41)** | `measure_single_shot` ($\sim 5\text{ s}$) $\rightarrow$ `read_measurement` | Restituisce $\text{CO}_2$, T e RH validi su richiesta singola. |
| **Single-Shot RHT-Only** | `measure_single_shot_rht_only` ($\sim 50\text{ ms}$) $\rightarrow$ `read_measurement` | Restituisce `CO2 = 0` e valori validi di T e RH. |

### 3.4 Test Configurazione e Compensazione (RAM Volatile)
Verificare scrittura e rilettura in stato *idle* (eccetto pressione):
* `set_temperature_offset(2.0)` $\rightarrow$ `get_temperature_offset()` $\approx 2.0^\circ\text{C}$.
* `set_sensor_altitude(100)` $\rightarrow$ `get_sensor_altitude()` $= 100\text{ m}$.
* `set_automatic_self_calibration_enabled(0)` $\rightarrow$ verifica `0`, poi ripristino a `1` $\rightarrow$ verifica `1`.
* `set_ambient_pressure(1013)` durante misura periodica $\rightarrow$ ACK I2C senza interrompere il flusso.

### 3.5 Test Power Management
1. In stato *idle*, inviare `power_down`.
2. Attendere $2\text{ s}$, inviare `wake_up` *(nota: da datasheet non restituisce ACK su I2C; attendere $20\text{ ms}$ prima del comando successivo)*.
3. Verificare il risveglio leggendo `get_serial_number`.

### 3.6 Test EEPROM, FRC e Ripristino Finale
* `reinit`: modificare un parametro in RAM (senza salvare), inviare `reinit`, verificare il ripristino del valore in EEPROM.
* `persist_settings` *(eseguire una sola volta)*: salvare un parametro, attendere $800\text{ ms}$, eseguire power cycle o `reinit` e verificare la persistenza.
* `perform_forced_recalibration`: testare dopo $> 3\text{ min}$ di stabilizzazione (verificare ritorno $\neq$ `0xFFFF`).
* `perform_factory_reset` *(ultimo comando dello Step 0)*: attesa $1200\text{ ms}$ per consegnare il sensore allo Step 1 in stato di fabbrica pulito.

### 3.7 Criterio Go / No-Go
Lo Step 0 è superato solo se `perform_self_test == 0x0000`, zero errori CRC-8/NACK imprevisti, tutte le 4 modalità di misura + reattività fisica sono coerenti, e tutti i comandi di configurazione/power/EEPROM rispondono come da datasheet.

---

## 4. Specifiche del Firmware di Produzione (Step 1+)

### 4.1 Stack Tecnologico
* **Linguaggio / Framework:** **C/C++** (ESP-IDF nativo oppure framework Arduino tramite PlatformIO).
* **Motivazioni:** Gestione deterministica della memoria per operatività 24/7, server HTTP asincrono, libreria ufficiale Sensirion C/C++, Watchdog hardware (TWDT), supporto OTA dual-partition.

### 4.2 Architettura Hardware
* **MCU:** ESP32-S3 (Flash $\ge 4\text{ MB}$ con partizionamento dual-OTA + LittleFS/SPIFFS).
* **Bus I2C:** SDA/SCL a $100\text{ kHz}$ con pull-up da $4.7\text{ k}\Omega$ (se non presenti su breakout).
* **Alimentazione:** $5\text{ V}$ via USB-C con regolatore LDO $3.3\text{ V}$ da almeno $800\text{ mA} - 1\text{ A}$ (copre picco Wi-Fi TX + picco IR SCD41). Condensatori $100\ \mu\text{F} + 100\text{ nF}$ in prossimità dei pin VDD/GND dell'SCD41.
* **I/O Fisico:** 1 pulsante (es. GPIO0) per Factory Reset configurazione NVS (pressione $> 5\text{ s}$) + 1 LED di stato (stato AP/connessione/fault).

### 4.3 Macchina a Stati e Connettività
1. **`INIT`:** Inizializzazione NVS, bus I2C, `stop_periodic_measurement` + `reinit` SCD41, applicazione parametri configurati, avvio modalità *Low Power Periodic ($30\text{ s}$)* (o $5\text{ s}$ se configurata).
2. **`WIFI_CONNECTING`:**
   * Se credenziali assenti $\rightarrow$ **`AP_CONFIG_MODE`**.
   * Se presenti $\rightarrow$ tentativo connessione max $30\text{ s}$.
   * In caso di caduta Wi-Fi a runtime $\rightarrow$ riconnessione in background con *exponential backoff* ($5\text{ s}, 10\text{ s}, 30\text{ s}$, max $60\text{ s}$) senza riavviare la MCU.
3. **`AP_CONFIG_MODE`:**
   * Attiva SoftAP (`CO2-Studio-Setup-XXXX`) + DNS Captive Portal.
   * Espone la Web UI di management su `192.168.4.1`.
   * Timeout di sicurezza ($10\text{ min}$): se presenti credenziali valide in NVS, riavvia per ritentare la connessione alla LAN.
4. **`RUNNING`:**
   * mDNS attivo (es. `http://co2-studio.local`).
   * Client MQTT con **LWT (Last Will and Testament)**.
   * Polling non bloccante `get_data_ready_status()`; scarto prima lettura; verifica CRC-8; pubblicazione MQTT.

### 4.4 Protocollo MQTT
* **Base Topic configurabile:** `<base_topic>` (es. `home/studio/co2_node`)
* **Topic Pubblicati:**
  * `<base_topic>/status` (Retained, QoS 1): `"online"` all'avvio; LWT imposta `"offline"` su disconnessione anomala.
  * `<base_topic>/telemetry` (QoS 0 o 1): payload JSON con soli dati nativi del sensore e diagnostica minima:
    ```json
    {
      "co2_ppm": 742,
      "temperature_c": 22.4,
      "humidity_rh": 48.2,
      "rssi_dbm": -58,
      "uptime_s": 86420
    }
    ```
  * *(Opzionale, attivabile da Web UI)* **Home Assistant MQTT Auto-Discovery:** pubblicazione su `homeassistant/sensor/<device_id>/.../config` (retained) per i soli 3 sensori nativi ($\text{CO}_2$, Temperatura, Umidità).
* **Topic Sottoscritti (Comandi Remoti):**
  * `<base_topic>/cmd/ambient_pressure`: valore numerico in hPa (es. `1018`) per compensazione barometrica dinamica.
  * `<base_topic>/cmd/frc`: payload JSON `{"target_ppm": 420}` per avviare la routine FRC da remoto.

### 4.5 Pagina Web di Management
Asset HTML/CSS/JS minificati e compressi in `gzip` in flash, zero dipendenze CDN. Comunicazione tramite REST API JSON (`/api/status`, `/api/config`, `/api/sensor/frc`, `/api/logs`, `/api/ota`).

**Sezioni dell'interfaccia:**
1. **Dashboard:** Valori live ($\text{CO}_2$, Temperatura, Umidità) + diagnostica (IP, RSSI, stato MQTT, uptime, versione firmware, errori I2C, seriale SCD41).
2. **Rete:** Scansione Wi-Fi, SSID/Password, Hostname mDNS, DHCP o IP Statico (IP, Netmask, Gateway, DNS).
3. **MQTT:** Broker Host/IP, Porta (default 1883), Username/Password, Client ID, Base Topic, intervallo di pubblicazione, flag *Retain telemetry* e *Auto-Discovery*.
4. **Sensore SCD41 & Calibrazione:**
   * Modalità operativa: `Periodic (5s)` / `Low Power Periodic (30s)`.
   * `Temperature Offset` ($^\circ\text{C}$, step $0.1$) e `Altitudine` ($\text{m}$ s.l.m.).
   * Toggle **ASC** ON/OFF + `ASC Target` (default $400\text{ ppm}$).
   * **Wizard FRC:** campo target ppm + avvio con countdown di 3 minuti (stabilizzazione obbligatoria) e feedback esito (`OK` + correzione applicata / `Errore`).
   * Pulsante *Factory Reset Sensore* (`perform_factory_reset`).
5. **Sistema & Sicurezza:** HTTP Basic Auth opzionale, aggiornamento firmware **OTA** (upload `.bin`), *Riavvia Dispositivo*, *Factory Reset NVS*, visualizzazione log di sistema.

### 4.6 Requisiti Non Funzionali e Resilienza
* **Sicurezza credenziali:** Salvataggio in NVS; le password Wi-Fi e MQTT non vengono mai restituite in chiaro da `GET /api/config`.
* **Task Watchdog Timer (TWDT):** Attivo sui task critici (sensor polling, MQTT) con timeout $15-30\text{ s}$.
* **I2C Bus Recovery:** Dopo 3 errori consecutivi di lettura o CRC-8, esecuzione di sequenza di recovery su SCL e `reinit` del sensore prima di segnalare fault.
* **Logging:** Ring buffer in RAM (ultimi 50 eventi con timestamp) accessibile via `/api/logs` e Web UI.