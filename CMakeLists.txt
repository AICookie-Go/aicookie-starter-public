cmake_minimum_required(VERSION 3.16)

# aicookie-starter — AICookie 掌机创作者基线固件
# 组件目录固定为仓库根的 components/
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(aicookie_starter)
