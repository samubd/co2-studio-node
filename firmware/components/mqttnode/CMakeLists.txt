# Parte pura (topic, set, JSON, comandi, macchina a stati della connessione): nessuna dipendenza da esp-mqtt o
# FreeRTOS, compila anche sul PC. Client MQTT e pubblicazioni: solo su board (spec 003 T2).
set(srcs "mqttnode_topic.c" "mqttnode_set.c" "mqttnode_json.c" "mqttnode_cmd.c" "mqttnode_conn.c")
set(extra_priv "")

idf_build_get_property(target IDF_TARGET)
if(NOT target STREQUAL "linux")
    list(APPEND srcs "mqttnode_client.c")
    set(extra_priv config evlog measure mqtt esp_timer esp_app_format esp_system freertos log)
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES config
                       PRIV_REQUIRES cjson netmgr ${extra_priv})
