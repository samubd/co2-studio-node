idf_component_register(SRCS "test_main.c" "test_cli.c" "test_board.c" "test_i2c.c" "test_scd41.c" "test_scd41_cli.c" "test_config_schema.c" "test_evlog.c" "test_measure.c" "test_netmgr_ui.c" "test_mqttnode.c" "fake_hal.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES unity cli board sysinfo i2c_bus scd41 config evlog measure netmgr ui mqttnode cjson
                       WHOLE_ARCHIVE)
