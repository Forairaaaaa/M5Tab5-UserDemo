idf_component_register(SRCS "panel.c" PRIV_REQUIRES m5stack_tab5)
if(TEST_SCANOUT)
    set(root "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
    target_sources(${COMPONENT_LIB} PRIVATE pattern.cpp
        "${root}/platforms/tab5/main/display/dsi_display.cpp"
        "${root}/platforms/tab5/main/display/warp_rows.cpp")
    target_include_directories(${COMPONENT_LIB} PRIVATE "${root}/app" "${root}/platforms/tab5/main")
    target_link_libraries(${COMPONENT_LIB} PRIVATE idf::mooncake-ui idf::esp_driver_ppa idf::esp_mm)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TEST_SCANOUT TAB5_DEVICE_DISPLAY=1)
endif()
