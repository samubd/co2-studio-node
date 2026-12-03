idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES config evlog measure i2c_bus cli sysinfo esp_app_format esp_system nvs_flash)
