set(srcs "sysinfo_fmt.c")

# Lettura di chip, flash, MAC, comandi CLI: solo su board. Sul PC (target linux) si compila la sola formattazione.
if(NOT CONFIG_IDF_TARGET_LINUX)
    list(APPEND srcs "sysinfo.c")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common
                       PRIV_REQUIRES cli log esp_system esp_hw_support esp_rom esp_timer spi_flash esp_app_format)
