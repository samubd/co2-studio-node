set(srcs "button_logic.c" "led_pattern.c")

# Task, GPIO e reset: solo su board. Sul PC (target linux) si compila la sola logica pura.
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "ui.c")
    set(extra_priv board config evlog measure freertos esp_timer log)
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common
                       PRIV_REQUIRES ${extra_priv})
