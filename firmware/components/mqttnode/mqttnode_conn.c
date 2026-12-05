/* Macchina a stati della connessione MQTT (pura). */
#include "mqttnode_conn.h"

#include <stddef.h>

#include "backoff.h"

void mqttnode_conn_init(mqttnode_conn_t *c)
{
    c->state = MQTTNODE_ST_DISABLED;
    c->failures = 0;
    c->reconnects = 0;
    c->ever_connected = false;
}

void mqttnode_conn_begin(mqttnode_conn_t *c)
{
    c->state = MQTTNODE_ST_CONNECTING;
    c->failures = 0;
}

void mqttnode_conn_stop(mqttnode_conn_t *c)
{
    c->state = MQTTNODE_ST_DISABLED;
    c->failures = 0;
}

bool mqttnode_conn_on_connected(mqttnode_conn_t *c)
{
    bool first = !c->ever_connected;
    if (!first) {
        c->reconnects++;
    }
    c->ever_connected = true;
    c->failures = 0;
    c->state = MQTTNODE_ST_CONNECTED;
    return first;
}

uint32_t mqttnode_conn_on_lost(mqttnode_conn_t *c, uint32_t *attempt)
{
    if (c->state == MQTTNODE_ST_DISABLED) {
        if (attempt != NULL) {
            *attempt = 0;
        }
        return 0;
    }
    c->state = MQTTNODE_ST_CONNECTING;
    c->failures++;
    if (attempt != NULL) {
        *attempt = c->failures;
    }
    return backoff_delay_s(c->failures);
}

bool mqttnode_conn_can_publish(const mqttnode_conn_t *c)
{
    return c->state == MQTTNODE_ST_CONNECTED;
}

const char *mqttnode_conn_state_name(mqttnode_state_t s)
{
    switch (s) {
    case MQTTNODE_ST_CONNECTING:
        return "connecting";
    case MQTTNODE_ST_CONNECTED:
        return "connected";
    default:
        return "disabled";
    }
}
