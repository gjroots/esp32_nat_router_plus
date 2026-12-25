idf_component_register(SRCS "cmd_router.c"
                    INCLUDE_DIRS .
                    REQUIRES console esp_wifi esp_driver_uart nvs_flash spi_flash)
