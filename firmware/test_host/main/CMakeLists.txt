idf_component_register(SRCS "test_main.c" "test_cli.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES unity cli
                       WHOLE_ARCHIVE)
