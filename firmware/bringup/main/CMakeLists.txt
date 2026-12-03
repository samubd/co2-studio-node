idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES board cli i2c_bus scd41 sysinfo esp_app_format)
