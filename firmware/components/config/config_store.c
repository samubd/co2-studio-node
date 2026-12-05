/* Archivio della configurazione: blob NVS (namespace "cfg") + versione schema, copie corrente e pending
 * protette da mutex, save atomico (validazione, NVS, commit, scambio), callback di modifica.
 * Nessun valore segreto nel log. */
#include "config.h"
#include "config_internal.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "evlog.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"

#define NVS_NS         "cfg"
#define NVS_KEY_BLOB   "blob"
#define NVS_KEY_VER    "ver"
#define SCHEMA_VERSION 1u
#define MAX_CALLBACKS  4
#define MAX_REBOOT_HOOKS 2

static const char *TAG = "config";

static char s_device_id[16];
static node_config_t s_cur;
static node_config_t s_pending;
static SemaphoreHandle_t s_mutex;
static bool s_inited;

static struct {
    config_change_cb_t cb;
    void *ctx;
} s_cbs[MAX_CALLBACKS];

/* Carica dal NVS; true se c'e' una configurazione valida. Altrimenti *why dice perche' i default
 * (NULL = semplicemente non ancora salvata). */
static bool load_from_nvs(node_config_t *c, const char **why)
{
    *why = NULL;
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return false;
    }
    if (err != ESP_OK) {
        *why = "nvs_open";
        return false;
    }
    bool ok = false;
    uint32_t ver = 0;
    size_t len = 0;
    err = nvs_get_u32(h, NVS_KEY_VER, &ver);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        /* namespace vuoto: mai salvato */
    } else if (err != ESP_OK || ver != SCHEMA_VERSION) {
        *why = "versione schema diversa";
    } else if (nvs_get_blob(h, NVS_KEY_BLOB, NULL, &len) != ESP_OK || len != sizeof(node_config_t)) {
        *why = "dimensione blob diversa";
    } else {
        node_config_t tmp;
        len = sizeof(tmp);
        if (nvs_get_blob(h, NVS_KEY_BLOB, &tmp, &len) != ESP_OK) {
            *why = "lettura blob";
        } else {
            const char *verr = NULL;
            if (!cfg_schema_validate(&tmp, &verr)) {
                *why = "blob non valido";
            } else {
                *c = tmp;
                ok = true;
            }
        }
    }
    nvs_close(h);
    return ok;
}

esp_err_t config_init(void)
{
    if (s_inited) {
        return ESP_OK;
    }
    s_mutex = xSemaphoreCreateMutex();
    if (s_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }
    uint8_t mac[6] = { 0 };
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(s_device_id, sizeof(s_device_id), "co2-%02x%02x%02x", mac[3], mac[4], mac[5]);

    node_config_t c;
    const char *why = NULL;
    if (!load_from_nvs(&c, &why)) {
        cfg_schema_defaults(&c, s_device_id);
        if (why != NULL) {
            evlog_add("config: default (%s)", why);
        }
    }
    s_cur = c;
    s_pending = c;
    s_inited = true;
    ESP_LOGI(TAG, "device_id=%s provisioned=%d", s_device_id, (int)config_is_provisioned());
    return ESP_OK;
}

void config_get(node_config_t *out)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    *out = s_cur;
    xSemaphoreGive(s_mutex);
}

const char *config_device_id(void)
{
    return s_device_id;
}

bool config_is_provisioned(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool p = s_cur.wifi_ssid[0] != '\0';
    xSemaphoreGive(s_mutex);
    return p;
}

esp_err_t config_register_change_cb(config_change_cb_t cb, void *ctx)
{
    if (cb == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = ESP_ERR_NO_MEM;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    for (int i = 0; i < MAX_CALLBACKS; i++) {
        if (s_cbs[i].cb == NULL) {
            s_cbs[i].cb = cb;
            s_cbs[i].ctx = ctx;
            err = ESP_OK;
            break;
        }
    }
    xSemaphoreGive(s_mutex);
    return err;
}

static config_reboot_hook_t s_hooks[MAX_REBOOT_HOOKS];

esp_err_t config_register_reboot_hook(config_reboot_hook_t hook)
{
    if (hook == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = ESP_ERR_NO_MEM;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    for (int i = 0; i < MAX_REBOOT_HOOKS; i++) {
        if (s_hooks[i] == NULL) {
            s_hooks[i] = hook;
            err = ESP_OK;
            break;
        }
    }
    xSemaphoreGive(s_mutex);
    return err;
}

void config_store_run_reboot_hooks(void)
{
    config_reboot_hook_t hooks[MAX_REBOOT_HOOKS];
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    memcpy(hooks, s_hooks, sizeof(hooks));
    xSemaphoreGive(s_mutex);
    for (int i = 0; i < MAX_REBOOT_HOOKS; i++) {
        if (hooks[i] != NULL) {
            hooks[i]();
        }
    }
}

bool config_store_set(const char *key, const char *value, const char **err)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool ok = cfg_schema_set(&s_pending, key, value, err);
    xSemaphoreGive(s_mutex);
    return ok;
}

void config_store_pending_get(node_config_t *out)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    *out = s_pending;
    xSemaphoreGive(s_mutex);
}

static esp_err_t write_nvs(const node_config_t *c)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_blob(h, NVS_KEY_BLOB, c, sizeof(*c));
    if (err == ESP_OK) {
        err = nvs_set_u32(h, NVS_KEY_VER, SCHEMA_VERSION);
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

esp_err_t config_store_save(uint32_t *changed, const char **err)
{
    *changed = 0;
    esp_err_t res = ESP_OK;
    config_change_cb_t cbs[MAX_CALLBACKS];
    void *ctxs[MAX_CALLBACKS];
    int ncb = 0;

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    if (!cfg_schema_validate(&s_pending, err)) {
        res = ESP_ERR_INVALID_ARG;
    } else {
        uint32_t groups = cfg_schema_diff_groups(&s_cur, &s_pending);
        if (groups != 0) {
            res = write_nvs(&s_pending);
            if (res == ESP_OK) {
                s_cur = s_pending;
                *changed = groups;
                for (int i = 0; i < MAX_CALLBACKS; i++) {
                    if (s_cbs[i].cb != NULL) {
                        cbs[ncb] = s_cbs[i].cb;
                        ctxs[ncb] = s_cbs[i].ctx;
                        ncb++;
                    }
                }
            }
        }
    }
    xSemaphoreGive(s_mutex);

    if (res == ESP_OK && *changed != 0) {
        char gs[40];
        cfg_schema_groups_str(*changed, gs, sizeof(gs));
        evlog_add("config: salvati %s", gs);
        for (int i = 0; i < ncb; i++) {
            cbs[i](*changed, ctxs[i]);
        }
    }
    return res;
}

esp_err_t config_save_config(const node_config_t *c, uint32_t *changed, const char **err)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_pending = *c;
    xSemaphoreGive(s_mutex);
    esp_err_t res = config_store_save(changed, err);
    if (res != ESP_OK) {
        config_store_discard(); /* niente pending a meta' */
    }
    return res;
}

void config_store_discard(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_pending = s_cur;
    xSemaphoreGive(s_mutex);
}

esp_err_t config_store_erase(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_all(h);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}
