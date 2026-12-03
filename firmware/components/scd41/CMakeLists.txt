set(sensirion_srcs "sensirion/scd4x_i2c.c" "sensirion/sensirion_common.c" "sensirion/sensirion_i2c.c")
set(srcs "scd41.c" "scd41_logic.c" "scd41_cli_args.c" ${sensirion_srcs})

# L'HAL su i2c_bus gira solo sulla board. Sul PC (target linux) i test forniscono un HAL finto
# (firmware/test_host/main/fake_hal.c) che implementa sensirion_i2c_hal.h e scd41_hal.h.
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "sensirion_i2c_hal.c" "scd41_cli.c")
    set(extra_priv i2c_bus esp_driver_i2c freertos cli esp_timer)
endif()

# "sensirion" e' pubblica solo perche' il HAL finto dei test include sensirion_i2c_hal.h.
idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include" "sensirion"
                       REQUIRES esp_common
                       PRIV_REQUIRES ${extra_priv})

# Sorgenti Sensirion non modificati: i loro avvisi non sono nostri (vedi sensirion/VERSION).
set_source_files_properties(${sensirion_srcs} PROPERTIES COMPILE_OPTIONS "-w")
