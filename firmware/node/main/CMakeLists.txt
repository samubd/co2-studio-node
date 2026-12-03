idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES config evlog cli sysinfo esp_app_format esp_system nvs_flash)
