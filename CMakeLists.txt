# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

# Add this line to disable the specific warning
add_compile_options(-Wno-missing-field-initializers)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# "Trim" the build. Include the minimal set of components, main, and anything it depends on.
idf_build_set_property(MINIMAL_BUILD ON)

set(PROJECT_VER "2.2.6")
project(xiaozhi)

set(ESP_DL_P4_COLOR_COMMON "${CMAKE_SOURCE_DIR}/managed_components/espressif__esp-dl/vision/image/isa/esp32p4/dl_esp32p4_color_common.S")
if(EXISTS "${ESP_DL_P4_COLOR_COMMON}")
    file(READ "${ESP_DL_P4_COLOR_COMMON}" ESP_DL_P4_COLOR_COMMON_CONTENT)
    string(REPLACE
        "    esp.vsld.8 \\qd, \\qs, \\q_tmp, trunc"
        "    esp.vsld.8 \\qd, \\qs, \\q_tmp"
        ESP_DL_P4_COLOR_COMMON_PATCHED
        "${ESP_DL_P4_COLOR_COMMON_CONTENT}")
    if(NOT ESP_DL_P4_COLOR_COMMON_PATCHED STREQUAL ESP_DL_P4_COLOR_COMMON_CONTENT)
        file(WRITE "${ESP_DL_P4_COLOR_COMMON}" "${ESP_DL_P4_COLOR_COMMON_PATCHED}")
        message(STATUS "Patched ESP-DL ESP32P4 color assembly for local assembler compatibility")
    endif()
endif()
