idf_component_register(SRCS "esp32_s3_rlcd_4in2.c"
                    INCLUDE_DIRS "include"
                    REQUIRES driver esp_lcd esp_lcd_st7305 esp_adc)
