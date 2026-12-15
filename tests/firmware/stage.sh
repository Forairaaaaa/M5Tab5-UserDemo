#!/usr/bin/env bash
# Standalone integration fixture until all panels use the common runtime.
# Copy only the files needed by this test. Never change the user's SDK or build tree.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d "${TMPDIR:-/tmp}/tab5-preview-XXXXXXXX")
cd "$root"
mkdir -p "$stage"/{dependencies,app/apps/utils/ui,app/assets,platforms/tab5/main}
cp -a dependencies/{mooncake,mooncake-ui} "$stage/dependencies/"
cp -a app/{ui,hal,diagnostics.h} "$stage/app/"
cp -a app/assets/{images,fonts,images.cmake,images.h,file_icons.h} "$stage/app/assets/"
cp -a app/apps/utils/audio "$stage/app/apps/utils/"
cp -a app/apps/utils/ui/format.h "$stage/app/apps/utils/ui/"
cp -a tools "$stage/"
cp -a platforms/tab5/{audio,components,partitions.csv} "$stage/platforms/tab5/"
cp -a platforms/tab5/main/{hal,display,input} tests/firmware/app_main.cpp "$stage/platforms/tab5/main/"
cd "$stage/platforms/tab5"

# Keep the HAL list, board checks and pinned device versions from the application.
# This test has its own entry and contains no widget views.
cat > CMakeLists.txt <<'EOF'
cmake_minimum_required(VERSION 3.21)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(EXTRA_COMPONENT_DIRS "../../dependencies/mooncake" "../../dependencies/mooncake-ui")
project(m5stack_tab5)
EOF
cat > ../../app/sources.cmake <<'EOF'
set(APP_LAYER_SRCS
    hal/hal.cpp
    apps/utils/audio/audio.cpp
    ui/runtime.cpp
    ui/overlay.cpp
    ui/switches.cpp
    ui/power.cpp
    ui/sd.cpp
    ui/i2c.cpp
    ui/gpio.cpp
    ui/serial.cpp
    ui/mic.cpp
    ui/music.cpp
    ui/preview.cpp
    ui/panel.cpp
    ui/rtc.cpp
    ui/home.cpp)
list(TRANSFORM APP_LAYER_SRCS PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
EOF
sed 's/SRCS "app_main.cpp"/SRCS "app_main.cpp" "display\/dsi_display.cpp"/' "$root/platforms/tab5/main/CMakeLists.txt" > main/CMakeLists.txt
sed '/esp_lvgl_port/d;/^  lvgl\/lvgl:/,+2d' "$root/platforms/tab5/main/idf_component.yml" > main/idf_component.yml
sed '/^# LVGL/,$d' "$root/platforms/tab5/main/Kconfig.projbuild" > main/Kconfig.projbuild
sed '/^CONFIG_LV/d' "$root/platforms/tab5/sdkconfig.defaults" > sdkconfig.defaults
printf '\nCONFIG_ESP_MAIN_TASK_STACK_SIZE=24576\nCONFIG_MCUI_ENABLE_KIT=n\n' >> sdkconfig.defaults
printf '%s\n' "$stage/platforms/tab5"
