idf_component_register(SRCS "ipp.c" "drivers/hp1020/raster.c" "drivers/hp1020/jbig_ar.c" "station.c" "printer.c" "drivers/hp1020/storage.c" "driver_fetch.c" "ota_online.c" "tinf/tinfgzip.c" "tinf/tinflate.c" "tinf/crc32.c" "tinf/adler32.c" INCLUDE_DIRS "." "drivers/hp1020" "tinf" REQUIRES usb esp_wifi esp_event esp_netif esp_http_server nvs_flash esp_timer json mbedtls esp_partition esp_app_format mdns app_update esp_http_client lwip
 EMBED_FILES "../assets/bingo-wechat.jpg" "pdf.gz" "worker.gz" "web.gz" EMBED_TXTFILES "release.pem")
target_compile_options(${COMPONENT_LIB} PRIVATE -O3)
