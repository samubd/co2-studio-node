set(srcs "backoff.c")

# Wi-Fi, esp_netif e mDNS: solo su board. Sul PC (target linux) si compila il solo backoff (puro).
# (si usa IDF_TARGET: nella prima passata di scansione i CONFIG_* non esistono ancora e 'mdns' non c'e' su linux)
idf_build_get_property(target IDF_TARGET)
if(NOT target STREQUAL "linux")
    list(APPEND srcs "netmgr.c")
    set(extra_priv config evlog esp_wifi esp_netif esp_event esp_timer log mdns)
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common
                       PRIV_REQUIRES ${extra_priv})
