set(TAB5_UI_SRCS
    ui/gpio.cpp
    ui/home.cpp
    ui/i2c.cpp
    ui/mic.cpp
    ui/music.cpp
    ui/overlay.cpp
    ui/panel.cpp
    ui/power.cpp
    ui/preview.cpp
    ui/rtc.cpp
    ui/sd.cpp
    ui/serial.cpp
    ui/switches.cpp
)
set(TAB5_SERVICE_SRCS
    apps/utils/audio/audio.cpp
    hal/hal.cpp
    # Generated application sources
)
list(TRANSFORM TAB5_UI_SRCS PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
list(TRANSFORM TAB5_SERVICE_SRCS PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
set(APP_LAYER_SRCS
    ${TAB5_UI_SRCS}
    ${TAB5_SERVICE_SRCS}
    "${CMAKE_CURRENT_LIST_DIR}/ui/runtime.cpp"
)
