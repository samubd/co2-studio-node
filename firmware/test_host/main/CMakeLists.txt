idf_component_register(SRCS "test_main.c" "test_cli.c" "test_board.c" "test_i2c.c" "test_scd41.c" "test_scd41_cli.c" "fake_hal.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES unity cli board sysinfo i2c_bus scd41
                       WHOLE_ARCHIVE)
