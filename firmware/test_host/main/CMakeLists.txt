idf_component_register(SRCS "test_main.c" "test_cli.c" "test_board.c" "test_i2c.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES unity cli board sysinfo i2c_bus
                       WHOLE_ARCHIVE)
