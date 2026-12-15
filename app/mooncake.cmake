# Mooncake v2.1.0 registers tests for its example programs even when examples
# are disabled. Build only its library sources in the desktop and replay builds.
set(mooncake_src "${CMAKE_CURRENT_LIST_DIR}/../dependencies/mooncake/src")
add_library(mooncake STATIC
    "${mooncake_src}/mooncake.cpp"
    "${mooncake_src}/ability/app_ability.cpp"
    "${mooncake_src}/ability/ui_ability.cpp"
    "${mooncake_src}/ability/worker_ability.cpp"
    "${mooncake_src}/ability_manager/ability_api_wrapping.cpp"
    "${mooncake_src}/ability_manager/ability_manager.cpp"
)
target_include_directories(mooncake PUBLIC "${mooncake_src}")
target_compile_features(mooncake PUBLIC cxx_std_17)
