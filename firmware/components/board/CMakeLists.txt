set(srcs "board_led_args.c")

# Hardware (GPIO, timer, comandi CLI): solo su board. Sul PC (target linux) si compila il solo parsing.
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "board.c" "board_cli.c")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_driver_gpio esp_timer cli log
                       REQUIRES esp_common)
