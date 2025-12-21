idf_component_register(SRCS "main.c" "spo2_algorithm.c"
                       PRIV_REQUIRES spi_flash
                       INCLUDE_DIRS ""
                       REQUIRES max30102 ssd1306 encoder driver esp_timer
                       )
