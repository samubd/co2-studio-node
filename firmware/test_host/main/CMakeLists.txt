idf_component_register(SRCS "test_main.c" "test_cli.c" "test_board.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES unity cli board sysinfo
                       WHOLE_ARCHIVE)
