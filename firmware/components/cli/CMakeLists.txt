set(srcs "cli_line.c" "cli.c")

# I/O vero (task di lettura da USB CDC, hook dei log): solo su hardware. Sul PC (target linux)
# si compila la sola logica, testabile con test_host.
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "cli_port.c")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common console
                       PRIV_REQUIRES log freertos)
