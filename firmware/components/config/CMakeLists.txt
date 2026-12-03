set(srcs "config_schema.c")

# NVS, mutex, callback e comandi CLI: solo su board. Sul PC (target linux) si compila il solo schema (puro).
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "config_store.c" "config_cli.c")
    set(extra_priv nvs_flash esp_hw_support esp_timer esp_system freertos log cli evlog)
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common
                       PRIV_REQUIRES ${extra_priv})
