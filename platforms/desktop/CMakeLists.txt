# Board variant for the app layer (see app/hal/board_variant.h): ON previews Tab5X, OFF previews Tab5.
option(TAB5_BOARD_TAB5X "Build the Tab5X launcher layout" ON)

set(MOONCAKE_BUILD_EXAMPLE OFF)
add_subdirectory(dependencies/mooncake)
set(SMOOTH_UI_TOOLKIT_BUILD_EXAMPLE OFF)
add_subdirectory(dependencies/smooth_ui_toolkit)
find_package(SDL2 REQUIRED)
find_package(Threads REQUIRED)
set(CONFIG_LV_BUILD_EXAMPLES OFF)
set(CONFIG_LV_BUILD_DEMOS OFF)
set(LV_CONF_INCLUDE_SIMPLE OFF)
set(LV_CONF_PATH ../../lv_conf.h)
add_subdirectory(dependencies/lvgl)
target_include_directories(lvgl PUBLIC ${SDL2_INCLUDE_DIRS})

include(app/sources.cmake)
include(app/assets/images.cmake)
add_executable(app_desktop_build
    platforms/desktop/main.cpp
    platforms/desktop/hal/hal_desktop.cpp
    platforms/desktop/hal/components/hal_audio.cpp
    platforms/desktop/hal/components/hal_lvgl.cpp
    ${APP_LAYER_SRCS}
)
tab5_embed_images(app_desktop_build "${TAB5_BOARD_TAB5X}")
target_compile_features(app_desktop_build PRIVATE cxx_std_20)
target_compile_definitions(app_desktop_build PRIVATE
    PLATFORM_BUILD_DESKTOP
    TAB5_BOARD_TAB5X=$<BOOL:${TAB5_BOARD_TAB5X}>
)
target_include_directories(app_desktop_build PRIVATE app)
target_link_libraries(app_desktop_build PRIVATE
    mooncake SDL2::SDL2 Threads::Threads lvgl smooth_ui_toolkit
)
set_target_properties(app_desktop_build PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/desktop"
)
