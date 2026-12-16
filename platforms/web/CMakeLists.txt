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
else()
    set(board_name M5Tab5)
endif()
configure_file("${CMAKE_CURRENT_LIST_DIR}/index.html" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/index.html" @ONLY)
