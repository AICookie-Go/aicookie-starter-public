set(INPUT_SRC
    "src/input_fsm.c"
    "src/input_abstraction.c"
)

if(CONFIG_INPUT_ABSTRACTION_ENABLE_LVGL)
    list(APPEND INPUT_SRC "src/input_lvgl.c")
endif()

# driver/gpio.h 由 esp_driver_gpio 提供。
# IDF 5.5+ 与 6.x 都有这个组件名（IDF 6 上它是唯一提供该头文件的组件），
# 所以直接按新名字声明，各目标通用（本仓库交付目标是 ESP32-S3）。
idf_component_register(
    SRCS ${INPUT_SRC}
    INCLUDE_DIRS "include" "src"
    REQUIRES esp_driver_gpio esp_timer
)
