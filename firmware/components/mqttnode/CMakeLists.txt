# Parte pura di mqttnode (topic, set, JSON, comandi): nessuna dipendenza da esp-mqtt o FreeRTOS, compila anche sul PC.
# Client MQTT, LWT, pubblicazioni e OTA arrivano con la spec 003 T2/T3 (solo su board).
set(srcs "mqttnode_topic.c" "mqttnode_set.c" "mqttnode_json.c" "mqttnode_cmd.c")

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES config
                       PRIV_REQUIRES cjson)
