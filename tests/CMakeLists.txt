cmake_minimum_required(VERSION 3.21)
project(tab5_tests LANGUAGES CXX)
enable_testing()

set(root "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(MCUI_ENABLE_KIT ON)
include("${root}/app/sources.cmake")
add_subdirectory("${root}/dependencies/mooncake-ui" mcui)
include("${root}/app/assets/images.cmake")

foreach(board IN ITEMS tab5 tab5x)
    if(board STREQUAL tab5x)
        set(use_tab5x 1)
    else()
        set(use_tab5x 0)
    endif()
    add_library(assets_${board} STATIC)
    tab5_embed_images(assets_${board} "${use_tab5x}")
    target_compile_definitions(assets_${board} PUBLIC TAB5_BOARD_TAB5X=${use_tab5x})
    target_include_directories(assets_${board} PUBLIC "${root}/app")
    target_link_libraries(assets_${board} PUBLIC mcui::render)
    add_executable(images_${board} assets/images.cpp)
    target_link_libraries(images_${board} PRIVATE assets_${board})
    add_test(NAME images_${board} COMMAND images_${board})
endforeach()

add_executable(fonts assets/fonts.cpp)
target_include_directories(fonts PRIVATE "${root}/app")
target_link_libraries(fonts PRIVATE mcui::render)
add_test(NAME fonts COMMAND fonts)
set_tests_properties(fonts PROPERTIES ENVIRONMENT "FONTCONFIG_FILE=/dev/null;FONTCONFIG_PATH=/nonexistent")

add_executable(renderer graphics/renderer.cpp)
target_link_libraries(renderer PRIVATE assets_tab5)
add_test(NAME renderer COMMAND renderer)

add_executable(web_signals web/signals.cpp)
target_compile_features(web_signals PRIVATE cxx_std_20)
target_include_directories(web_signals PRIVATE "${root}/platforms")
add_test(NAME web_signals COMMAND web_signals)

find_package(SDL2 REQUIRED)
foreach(board IN ITEMS tab5 tab5x)
    add_library(desktop_${board} STATIC
        ${TAB5_APP_SRCS}
        "${root}/platforms/common/card_warp.cpp"
        "${root}/platforms/desktop/sdl_display.cpp")
    target_include_directories(desktop_${board} PUBLIC "${root}/platforms/desktop" "${root}/platforms")
    target_link_libraries(desktop_${board} PUBLIC assets_${board} mcui::kit SDL2::SDL2)
    add_library(services_${board} OBJECT
        ${TAB5_SERVICE_SRCS}
        "${root}/platforms/common/simulated_hal.cpp"
        "${root}/platforms/desktop/hal/hal_desktop.cpp"
        "${root}/platforms/desktop/hal/components/hal_audio.cpp")
    target_link_libraries(services_${board} PUBLIC desktop_${board})
    add_executable(runtime_${board} app.cpp)
    target_include_directories(runtime_${board} PRIVATE "${root}/platforms/tab5/main")
    target_link_libraries(runtime_${board} PRIVATE services_${board})
    add_test(NAME runtime_${board} COMMAND runtime_${board})
    add_executable(services_${board}_test platform/services.cpp)
    target_link_libraries(services_${board}_test PRIVATE services_${board})
    add_test(NAME services_${board} COMMAND services_${board}_test)
    set_tests_properties(services_${board} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    foreach(replay IN ITEMS
            home/home home/home_view home/switches home/backdrop
            panels/opening panels/interrupt panels/audio/mic panels/audio/music
            panels/media/preview panels/media/sd
            panels/ports/gpio panels/ports/i2c panels/ports/serial
            panels/system/chip panels/system/magic panels/system/imu panels/system/power panels/system/rtc)
        get_filename_component(name "${replay}" NAME)
        set(target "${name}_${board}")
        add_executable(${target} "views/${replay}.cpp")
        target_include_directories(${target} PRIVATE graphics views/panels)
        target_link_libraries(${target} PRIVATE desktop_${board})
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai")
    endforeach()
    target_sources(chip_${board} PRIVATE "${root}/platforms/common/simulated_hal.cpp")
    add_test(NAME reduced_motion_${board} COMMAND opening_${board} --reduced-motion)
    set_tests_properties(reduced_motion_${board} PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai")
    set_tests_properties(home_${board} runtime_${board} PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai;SDL_VIDEODRIVER=dummy")
endforeach()

add_executable(entrance graphics/entrance.cpp)
target_link_libraries(entrance PRIVATE desktop_tab5)
add_test(NAME entrance COMMAND entrance)

find_package(Threads REQUIRED)
add_executable(camera platform/camera.cpp)
target_compile_features(camera PRIVATE cxx_std_20)
target_include_directories(camera PRIVATE "${root}/app" "${root}/platforms/tab5/main")
target_link_libraries(camera PRIVATE Threads::Threads)
add_test(NAME camera COMMAND camera)
set_tests_properties(camera PROPERTIES TIMEOUT 15)

add_executable(scanout platform/scanout.cpp)
target_include_directories(scanout PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${root}/platforms/tab5/main")
target_link_libraries(scanout PRIVATE device_tab5x)
add_test(NAME scanout COMMAND scanout)

add_executable(pointer platform/pointer.cpp)
target_compile_features(pointer PRIVATE cxx_std_20)
target_include_directories(pointer PRIVATE "${root}/app" "${root}/platforms/tab5/main")
target_link_libraries(pointer PRIVATE Threads::Threads)
add_test(NAME pointer COMMAND pointer)

add_executable(overlay widgets/overlay.cpp)
target_include_directories(overlay PRIVATE graphics)
target_link_libraries(overlay PRIVATE desktop_tab5)
add_test(NAME overlay COMMAND overlay)

# Exercise the device compositor against the same input and RGB565 strip replay as the simulator.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(shadow_table "${CMAKE_CURRENT_BINARY_DIR}/shadow_table.inc")
set(shadow_script "${root}/tools/bake_shadow.py")
add_custom_command(OUTPUT "${shadow_table}"
    COMMAND "${Python3_EXECUTABLE}" "${shadow_script}" "${shadow_table}"
    DEPENDS "${shadow_script}"
    VERBATIM)
add_custom_target(shadow_table DEPENDS "${shadow_table}")
set(device_sources ${TAB5_APP_SRCS})
list(FILTER device_sources EXCLUDE REGEX "/(graphics/backdrop|app|views/boot|graphics/entrance)[.]cpp$")
foreach(board IN ITEMS tab5 tab5x)
    add_library(device_${board} STATIC
        ${device_sources}
        "${root}/platforms/tab5/main/display/card_warp.cpp"
        "${root}/platforms/tab5/main/display/backdrop.cpp"
        "${root}/platforms/tab5/main/display/gaussian.cpp"
        "${root}/platforms/tab5/main/display/shadow.cpp"
        "${root}/platforms/tab5/main/display/warp_rows.cpp")
    add_dependencies(device_${board} shadow_table)
    target_include_directories(device_${board} PUBLIC "${root}/platforms/tab5/main" PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(device_${board} PUBLIC TAB5_DEVICE_DISPLAY=1)
    target_link_libraries(device_${board} PUBLIC assets_${board} mcui::kit)
    foreach(replay IN ITEMS backdrop card_warp)
        set(target "${replay}_device_${board}")
        add_executable(${target} "platform/${replay}.cpp")
        target_include_directories(${target} PRIVATE views/panels graphics)
        target_link_libraries(${target} PRIVATE device_${board})
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai")
    endforeach()
endforeach()
