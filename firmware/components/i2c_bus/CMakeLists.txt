set(srcs "i2c_scan.c")

# Bus, probe e comandi CLI: solo su board. Sul PC (target linux) si compila la sola logica pura (scan, frequenza).
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "i2c_bus.c" "i2c_cli.c")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common esp_driver_i2c
                       PRIV_REQUIRES board cli log esp_timer)
