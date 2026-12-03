set(srcs "evlog_ring.c")

# Mutex, timer, ESP_LOGI e comando CLI: solo su board. Sul PC (target linux) si compila il solo ring buffer.
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "evlog.c" "evlog_cli.c")
    set(extra_priv freertos log esp_timer cli)
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common
                       PRIV_REQUIRES ${extra_priv})
