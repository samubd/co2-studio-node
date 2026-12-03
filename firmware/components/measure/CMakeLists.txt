set(srcs "measure_avg.c" "measure_logic.c")

# Task di misura, FreeRTOS, TWDT e comandi CLI: solo su board. Sul PC (target linux) si compila la sola logica pura.
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "measure.c" "measure_cli.c")
    set(extra_priv scd41 i2c_bus config evlog cli freertos esp_timer esp_system log)
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common
                       PRIV_REQUIRES ${extra_priv})
