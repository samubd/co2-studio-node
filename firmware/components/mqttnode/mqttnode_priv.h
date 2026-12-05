/* Interno a mqttnode: parsing JSON dei payload (copia NUL-terminata, limite di lunghezza). */
#pragma once

#include <stddef.h>

#include "cJSON.h"

/* Parsing di un payload non NUL-terminato (come arriva da esp-mqtt). Restituisce l'albero (da liberare con
 * cJSON_Delete) o NULL con *err = too_long | invalid_json. Testo dopo il valore JSON = invalid_json. */
cJSON *mqttnode_parse_payload(const char *payload, size_t len, const char **err);

void mqttnode_set_err(const char **err, const char *msg);
