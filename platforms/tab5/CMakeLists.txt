cmake_minimum_required(VERSION 3.21)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

set(EXTRA_COMPONENT_DIRS
    "../../dependencies/mooncake"
    "../../dependencies/mooncake-ui"
)

project(m5stack_tab5)
