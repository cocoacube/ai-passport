# demo_*.c / ui_pixel.c 是上游硬件测试页，只供 host tests 使用，不编入本应用固件。
idf_component_register(
    SRCS "main.c"
         "pomodoro_core.c"
         "../assets/fonts/app_font_20.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_hw_support esp_timer
)
