if(NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/site")
endif()

tab5_add_simulator(app_web_build platforms/web/main.cpp)
target_link_libraries(app_web_build PRIVATE mcui_wasm)
target_compile_options(app_web_build PRIVATE -msimd128)
target_link_options(app_web_build PRIVATE
    -msimd128
    -sENVIRONMENT=web
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sINITIAL_MEMORY=32MB
    -sSTACK_SIZE=1MB
    -sALLOW_MEMORY_GROWTH=1
)
set_target_properties(app_web_build PROPERTIES OUTPUT_NAME app SUFFIX ".js")

if(TAB5_BOARD_TAB5X)
    set(board_name M5Tab5X)
    target_sources(app_web_build PRIVATE app/graphics/card_warp.cpp platforms/web/card_warp.cpp)
    target_compile_definitions(app_web_build PRIVATE TAB5_CARD_WARP=1)
else()
    set(board_name M5Tab5)
endif()

# Publish the page after linking so its asset URLs identify this board's actual build.
set(page_script "${CMAKE_CURRENT_LIST_DIR}/page.cmake")
set_property(TARGET app_web_build APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/index.html" "${page_script}")
add_custom_command(TARGET app_web_build POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-Dsite=$<TARGET_FILE_DIR:app_web_build>" "-Dboard_name=${board_name}"
            -P "${page_script}"
    BYPRODUCTS "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/index.html"
    VERBATIM)
