cmake_minimum_required(VERSION 3.21)
project(tab5_tests LANGUAGES CXX)
enable_testing()

set(root "${CMAKE_CURRENT_SOURCE_DIR}/..")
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
    add_executable(images_${board} images.cpp)
    target_link_libraries(images_${board} PRIVATE assets_${board})
    add_test(NAME images_${board} COMMAND images_${board})
endforeach()

add_executable(fonts fonts.cpp)
target_include_directories(fonts PRIVATE "${root}/app")
target_link_libraries(fonts PRIVATE mcui::render)
add_test(NAME fonts COMMAND fonts)
set_tests_properties(fonts PROPERTIES ENVIRONMENT "FONTCONFIG_FILE=/dev/null;FONTCONFIG_PATH=/nonexistent")

add_executable(renderer renderer.cpp)
target_link_libraries(renderer PRIVATE assets_tab5)
add_test(NAME renderer COMMAND renderer)

find_package(SDL2 REQUIRED)
include("${root}/app/mooncake.cmake")
foreach(board IN ITEMS tab5 tab5x)
    add_library(desktop_${board} STATIC
        "${root}/app/ui/home.cpp"
        "${root}/app/ui/overlay.cpp"
        "${root}/app/ui/switches.cpp"
        "${root}/app/ui/power.cpp"
        "${root}/app/ui/sd.cpp"
        "${root}/app/ui/i2c.cpp"
        "${root}/app/ui/gpio.cpp"
        "${root}/app/ui/serial.cpp"
        "${root}/app/ui/mic.cpp"
        "${root}/app/ui/music.cpp"
        "${root}/app/ui/preview.cpp"
        "${root}/app/ui/panel.cpp"
        "${root}/app/ui/rtc.cpp"
        "${root}/platforms/desktop/sdl_display.cpp")
    target_include_directories(desktop_${board} PUBLIC "${root}/platforms/desktop")
    target_link_libraries(desktop_${board} PUBLIC assets_${board} mcui::core SDL2::SDL2)
    add_library(services_${board} OBJECT
        "${root}/app/hal/hal.cpp"
        "${root}/app/apps/utils/audio/audio.cpp"
        "${root}/platforms/desktop/hal/hal_desktop.cpp"
        "${root}/platforms/desktop/hal/components/hal_audio.cpp")
    target_link_libraries(services_${board} PUBLIC desktop_${board})
    add_executable(runtime_${board} runtime.cpp "${root}/app/ui/runtime.cpp")
    target_include_directories(runtime_${board} PRIVATE "${root}/platforms/tab5/main")
    target_link_libraries(runtime_${board} PRIVATE services_${board} mooncake)
    add_test(NAME runtime_${board} COMMAND runtime_${board})
    add_executable(services_${board}_test services.cpp "${root}/app/ui/runtime.cpp")
    target_link_libraries(services_${board}_test PRIVATE services_${board} mooncake)
    add_test(NAME services_${board} COMMAND services_${board}_test)
    set_tests_properties(services_${board} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    foreach(panel IN ITEMS power sd i2c gpio serial mic music preview rtc)
        add_executable(${panel}_${board} ${panel}.cpp)
        target_link_libraries(${panel}_${board} PRIVATE desktop_${board})
        add_test(NAME ${panel}_${board} COMMAND ${panel}_${board})
        set_tests_properties(${panel}_${board} PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai")
    endforeach()
    add_executable(switches_${board} switches.cpp)
    target_link_libraries(switches_${board} PRIVATE desktop_${board})
    add_test(NAME switches_${board} COMMAND switches_${board})
    set_tests_properties(switches_${board} PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai")
    add_executable(home_${board} home.cpp)
    target_link_libraries(home_${board} PRIVATE desktop_${board})
    add_test(NAME home_${board} COMMAND home_${board})
    set_tests_properties(home_${board} runtime_${board} PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai;SDL_VIDEODRIVER=dummy")
endforeach()

find_package(Threads REQUIRED)
add_executable(camera camera.cpp)
target_compile_features(camera PRIVATE cxx_std_20)
target_include_directories(camera PRIVATE "${root}/app")
target_link_libraries(camera PRIVATE Threads::Threads)
add_test(NAME camera COMMAND camera)
set_tests_properties(camera PROPERTIES TIMEOUT 15)

add_executable(scanout scanout.cpp)
target_include_directories(scanout PRIVATE "${root}/platforms/tab5/main")
target_link_libraries(scanout PRIVATE assets_tab5)
add_test(NAME scanout COMMAND scanout)

add_executable(pointer pointer.cpp)
target_compile_features(pointer PRIVATE cxx_std_20)
target_include_directories(pointer PRIVATE "${root}/app" "${root}/platforms/tab5/main")
target_link_libraries(pointer PRIVATE Threads::Threads)
add_test(NAME pointer COMMAND pointer)

add_executable(overlay overlay.cpp)
target_link_libraries(overlay PRIVATE desktop_tab5)
add_test(NAME overlay COMMAND overlay)
