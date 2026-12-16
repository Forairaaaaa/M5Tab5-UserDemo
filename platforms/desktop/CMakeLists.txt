# Board variant for the app layer (see app/hal/board_variant.h): ON previews Tab5X, OFF previews Tab5.
option(TAB5_BOARD_TAB5X "Build the Tab5X launcher layout" ON)

set(MCUI_ENABLE_KIT OFF)
add_subdirectory(dependencies/mooncake-ui)
find_package(SDL2 REQUIRED)
find_package(Threads REQUIRED)
find_package(OpenMP QUIET COMPONENTS CXX)

include(app/sources.cmake)
include(app/assets/images.cmake)
add_executable(app_desktop_build
    platforms/desktop/main.cpp
    platforms/common/simulated_hal.cpp
    platforms/desktop/hal/hal_desktop.cpp
    platforms/desktop/hal/components/hal_audio.cpp
    platforms/desktop/sdl_display.cpp
    ${APP_LAYER_SRCS}
)
tab5_embed_images(app_desktop_build "${TAB5_BOARD_TAB5X}")
target_compile_features(app_desktop_build PRIVATE cxx_std_20)
target_compile_definitions(app_desktop_build PRIVATE
    PLATFORM_BUILD_DESKTOP
    TAB5_BOARD_TAB5X=$<BOOL:${TAB5_BOARD_TAB5X}>
)
target_include_directories(app_desktop_build PRIVATE app platforms)
target_link_libraries(app_desktop_build PRIVATE
    SDL2::SDL2 Threads::Threads mcui::core mcui::render
)
set_target_properties(app_desktop_build PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/desktop"
)
if(OpenMP_CXX_FOUND)
    target_link_libraries(app_desktop_build PRIVATE OpenMP::OpenMP_CXX)
endif()
