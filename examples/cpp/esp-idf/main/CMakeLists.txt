idf_component_register(SRCS "platform.cpp" "commands.cpp"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_uart esp_driver_gpio)
