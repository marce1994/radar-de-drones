idf_component_register(SRCS "main.c" "radar_core.c" "radar_draw.c" INCLUDE_DIRS "."
                       REQUIRES esp_driver_spi esp_driver_gpio esp_driver_uart esp_timer)
