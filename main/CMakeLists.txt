set(main_srcs
    "main.cpp"
    "app/src/app_display.cpp"
    "app/src/app_system.cpp"
    "app/src/app_system_task.cpp"
    "bsp/src/bsp_board.cpp"
    "bsp/src/bsp_bus_i2c.cpp"
    "bsp/src/bsp_isr.cpp"
    "bsp/src/bsp_lcd.cpp"
    "bsp/src/bsp_pmu.cpp"
    "bsp/src/bsp_touch.cpp"
    "utils/src/button_core.c"
)

idf_component_register(
    SRCS ${main_srcs}
    INCLUDE_DIRS
        "."
        "app/include"
        "bsp/include"
        "components/include"
        "utils/include"
    REQUIRES
        driver
        esp_lcd
        esp_timer
        lvgl
)
