idf_component_register(SRCS "test_st7305_lvgl_port.c" "test_st7305_lvgl.c" "test_st7305.c" "test_st7305_avi.c" "test_st7305_avi_panel.c" "test_st7305_gfx.c" "main.c"
                    REQUIRES driver esp_lcd_st7305 esp_lcd_st7305_gfx esp_timer avi_player fatfs esp_driver_sdmmc esp32_s3_rlcd_4in2 lvgl esp_lvgl_adapter esp_lvgl_port
                    INCLUDE_DIRS ".")
