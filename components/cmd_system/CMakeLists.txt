idf_component_register(SRCS "cmd_system.c"
                    INCLUDE_DIRS .
                    REQUIRES console esp_driver_uart esp_driver_gpio esp_wifi spi_flash esp_app_format)