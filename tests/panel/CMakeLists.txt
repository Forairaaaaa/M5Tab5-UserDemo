cmake_minimum_required(VERSION 3.21)
set(EXTRA_COMPONENT_DIRS
    "../../platforms/tab5/components/m5stack_tab5"
    "../../platforms/tab5/components/esp_lcd_st7121")
set(COMPONENTS main)
option(TEST_SCANOUT "Render a landscape diagnostic pattern" OFF)
if(TEST_SCANOUT)
    list(APPEND EXTRA_COMPONENT_DIRS "../../dependencies/mooncake-ui")
    list(APPEND COMPONENTS mooncake-ui esp_driver_ppa esp_mm)
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(panel_test)
