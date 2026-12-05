idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES config evlog measure mqttnode netmgr ui i2c_bus cli sysinfo esp_app_format esp_system esp_timer
                                     nvs_flash freertos)
