/* Wi-Fi STA con riconnessione a backoff, IP statico facoltativo e mDNS. Nessuna credenziale nel log. */
#include "netmgr.h"

#include <stdio.h>
#include <string.h>

#include "backoff.h"
#include "config.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "evlog.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mdns.h"

static const char *TAG = "netmgr";

#define RETURN_IF_ERR(expr)          \
    do {                             \
        esp_err_t err_ = (expr);     \
        if (err_ != ESP_OK) {        \
            return err_;             \
        }                            \
    } while (0)

static bool s_started;
static bool s_mdns_up;
static bool s_had_ip;
static uint32_t s_failures;   /* fallimenti consecutivi dall'ultimo IP */
static uint32_t s_reconnects;
static volatile uint32_t s_disc_events; /* eventi DISCONNECTED gia' gestiti (per debug wifi_drop) */
static bool s_connected;
static char s_ip[16];
static char s_hostname[33];
static esp_timer_handle_t s_retry_timer;
static netmgr_link_cb_t s_cb;
static void *s_cb_ctx;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

static const char *reason_name(int r, char *buf, size_t n)
{
    switch (r) {
    case WIFI_REASON_ASSOC_LEAVE:
        return "assoc_leave";
    case WIFI_REASON_AUTH_EXPIRE:
        return "auth_expire";
    case WIFI_REASON_AUTH_FAIL:
        return "auth_fail";
    case WIFI_REASON_ASSOC_FAIL:
        return "assoc_fail";
    case WIFI_REASON_NO_AP_FOUND:
        return "no_ap_found";
    case WIFI_REASON_BEACON_TIMEOUT:
        return "beacon_timeout";
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        return "handshake_timeout";
    case WIFI_REASON_CONNECTION_FAIL:
        return "connection_fail";
    default:
        snprintf(buf, n, "codice_%d", r);
        return buf;
    }
}

/* Programma il prossimo tentativo dopo il numero corrente di fallimenti. */
static void schedule_retry(void)
{
    uint32_t delay_s = backoff_delay_s(s_failures);
    evlog_add("wifi: tentativo %u fra %u s", (unsigned)(s_failures + 1), (unsigned)delay_s);
    esp_timer_stop(s_retry_timer);   /* errore ignorato: non era attivo */
    if (esp_timer_start_once(s_retry_timer, (uint64_t)delay_s * 1000000ULL) != ESP_OK) {
        ESP_LOGE(TAG, "timer di riconnessione non avviato");
    }
}

static void retry_cb(void *arg)
{
    (void)arg;
    esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) {
        /* niente evento DISCONNECTED in questo caso: e' un fallimento e si riprova col backoff */
        ESP_LOGW(TAG, "esp_wifi_connect: %s", esp_err_to_name(err));
        s_failures++;
        schedule_retry();
    }
}

static void start_mdns(void)
{
    if (s_mdns_up) {
        return;
    }
    if (mdns_init() != ESP_OK || mdns_hostname_set(s_hostname) != ESP_OK) {
        evlog_add("mdns: avvio fallito");
        return;
    }
    mdns_instance_name_set("CO2 Studio node");
    s_mdns_up = true;
    ESP_LOGI(TAG, "mDNS attivo: %s.local", s_hostname);
}

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    if (id == WIFI_EVENT_STA_START) {
        esp_err_t err = esp_wifi_connect();   /* primo tentativo subito */
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "esp_wifi_connect: %s", esp_err_to_name(err));
            s_failures++;
            schedule_retry();
        }
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        char tmp[16];
        evlog_add("wifi: disconnesso %s", reason_name(d->reason, tmp, sizeof(tmp)));
        portENTER_CRITICAL(&s_lock);
        bool was = s_connected;
        s_connected = false;
        s_ip[0] = '\0';
        portEXIT_CRITICAL(&s_lock);
        s_failures++;
        if (was && s_cb != NULL) {
            s_cb(false, s_cb_ctx);
        }
        schedule_retry();
        s_disc_events++;
    }
}

static void on_ip_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)id;
    const ip_event_got_ip_t *e = data;
    char ip[16];
    esp_ip4addr_ntoa(&e->ip_info.ip, ip, sizeof(ip));
    esp_timer_stop(s_retry_timer);
    s_failures = 0;
    portENTER_CRITICAL(&s_lock);
    s_connected = true;
    memcpy(s_ip, ip, sizeof(s_ip));
    if (s_had_ip) {
        s_reconnects++;
    }
    s_had_ip = true;
    portEXIT_CRITICAL(&s_lock);
    evlog_add("wifi: ip %s", ip);
    start_mdns();
    if (s_cb != NULL) {
        s_cb(true, s_cb_ctx);
    }
}

/* IP statico (se configurato): dopo create_default_wifi_sta e prima dell'avvio. */
static void apply_static_ip(esp_netif_t *netif, const node_config_t *c)
{
    if (c->net_ip[0] == '\0') {
        return;   /* DHCP */
    }
    esp_netif_ip_info_t info = { 0 };
    if (esp_netif_str_to_ip4(c->net_ip, &info.ip) != ESP_OK || esp_netif_str_to_ip4(c->net_netmask, &info.netmask) != ESP_OK ||
        esp_netif_str_to_ip4(c->net_gateway, &info.gw) != ESP_OK) {
        evlog_add("net: ip statico non valido, uso DHCP");
        return;
    }
    esp_netif_dhcpc_stop(netif);
    esp_netif_set_ip_info(netif, &info);
    if (c->net_dns[0] != '\0') {
        esp_netif_dns_info_t dns = { 0 };
        if (esp_netif_str_to_ip4(c->net_dns, &dns.ip.u_addr.ip4) == ESP_OK) {
            dns.ip.type = ESP_IPADDR_TYPE_V4;
            esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns);
        }
    }
    ESP_LOGI(TAG, "IP statico configurato");
}

esp_err_t netmgr_start(netmgr_link_cb_t cb, void *ctx)
{
    if (s_started) {
        return ESP_OK;
    }
    node_config_t c;
    config_get(&c);
    if (c.wifi_ssid[0] == '\0') {
        return ESP_ERR_INVALID_STATE;
    }
    s_cb = cb;
    s_cb_ctx = ctx;
    strlcpy(s_hostname, c.net_hostname, sizeof(s_hostname));

    const esp_timer_create_args_t targs = { .callback = retry_cb, .name = "wifi_retry" };
    RETURN_IF_ERR(esp_timer_create(&targs, &s_retry_timer));
    RETURN_IF_ERR(esp_netif_init());
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    esp_netif_t *netif = esp_netif_create_default_wifi_sta();
    if (netif == NULL) {
        return ESP_FAIL;
    }
    esp_netif_set_hostname(netif, s_hostname);
    apply_static_ip(netif, &c);

    wifi_init_config_t icfg = WIFI_INIT_CONFIG_DEFAULT();
    RETURN_IF_ERR(esp_wifi_init(&icfg));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);   /* le credenziali sono gia' nella nostra NVS */
    RETURN_IF_ERR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL));
    RETURN_IF_ERR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_ip_event, NULL));

    wifi_config_t wc = { 0 };
    strlcpy((char *)wc.sta.ssid, c.wifi_ssid, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, c.wifi_password, sizeof(wc.sta.password));
    wc.sta.threshold.authmode = c.wifi_password[0] != '\0' ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    wc.sta.pmf_cfg.capable = true;
    /* Piu' AP con lo stesso SSID (mesh): scansione di tutti i canali e scelta dell'AP col segnale piu' forte */
    wc.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    wc.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    memset(&c, 0, sizeof(c));   /* contiene la password */

    esp_err_t e = esp_wifi_set_mode(WIFI_MODE_STA);
    if (e == ESP_OK) {
        e = esp_wifi_set_config(WIFI_IF_STA, &wc);
    }
    memset(&wc, 0, sizeof(wc));
    RETURN_IF_ERR(e);
    s_started = true;
    RETURN_IF_ERR(esp_wifi_start());
    /* Senza risparmio energetico: la board e' alimentata da USB e il modem sleep rende lento il mDNS (multicast) */
    esp_wifi_set_ps(WIFI_PS_NONE);
    return ESP_OK;
}

bool netmgr_get_ip(char *buf, size_t len)
{
    portENTER_CRITICAL(&s_lock);
    bool up = s_connected;
    strlcpy(buf, up ? s_ip : "", len);
    portEXIT_CRITICAL(&s_lock);
    return up;
}

bool netmgr_get_rssi(int *dbm)
{
    wifi_ap_record_t ap;
    if (!s_started || esp_wifi_sta_get_ap_info(&ap) != ESP_OK) {
        return false;
    }
    *dbm = ap.rssi;
    return true;
}

uint32_t netmgr_reconnects(void)
{
    portENTER_CRITICAL(&s_lock);
    uint32_t n = s_reconnects;
    portEXIT_CRITICAL(&s_lock);
    return n;
}

esp_err_t netmgr_debug_drop(void)
{
    if (!s_started) {
        return ESP_ERR_INVALID_STATE;
    }
    uint32_t before = s_disc_events;
    esp_err_t err = esp_wifi_disconnect();
    /* attende (max 1 s) che l'evento sia gestito: dopo l'OK lo stato e' gia' wifi_connecting */
    for (int i = 0; err == ESP_OK && i < 50 && s_disc_events == before; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return err;
}
