idf_component_register(
    SRCS "app_main.cpp" "display_driver_probe.cpp"
    INCLUDE_DIRS "." "include"
    REQUIRES arduino-esp32 esp_lcd_gc9a01 esp_driver_spi freertos
)
