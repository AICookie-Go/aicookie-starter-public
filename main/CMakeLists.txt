# 玩法入口源文件。默认是仓库自带的演示（首页卡片 + Beyond Orbit 小游戏）。
# tools/new_play.sh <名字> 会把它改成 plays/<名字>.c；--reset 改回演示。
# 只改这一行就能切玩法，不动其它源文件。
set(AICOOKIE_PLAY_SRC "landscape_ui.c")

idf_component_register(
    SRCS "${AICOOKIE_PLAY_SRC}" "board_port.c"
    INCLUDE_DIRS "." "../plays/counter"
    REQUIRES esp_lcd esp_driver_spi esp_timer esp_hw_support input_abstraction ble_provision
)
