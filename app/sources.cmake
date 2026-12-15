set(TAB5_UI_SRCS
    ui/core/boot.cpp
    ui/core/runtime.cpp
    ui/widgets/overlay.cpp
    ui/home/presenter.cpp
    ui/home/view.cpp
    ui/home/switches.cpp
    ui/panels/panel.cpp
    ui/panels/audio/microphone.cpp
    ui/panels/audio/music.cpp
    ui/panels/media/camera.cpp
    ui/panels/media/sd_card.cpp
    ui/panels/ports/gpio.cpp
    ui/panels/ports/i2c.cpp
    ui/panels/ports/rs485.cpp
    ui/panels/system/power.cpp
    ui/panels/system/rtc.cpp
)
set(TAB5_SERVICE_SRCS
    audio/tones.cpp
    hal/hal.cpp
)
list(TRANSFORM TAB5_UI_SRCS PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
list(TRANSFORM TAB5_SERVICE_SRCS PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
set(APP_LAYER_SRCS ${TAB5_UI_SRCS} ${TAB5_SERVICE_SRCS})
