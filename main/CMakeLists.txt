idf_component_register(SRCS "main.c" "st7796.c" "ft6336u.c" "lvgl_app.c"
                       REQUIRES esp_lcd lvgl esp_timer esp_driver_i2c
                       INCLUDE_DIRS ".")
