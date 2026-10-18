cmake_minimum_required(VERSION 3.21)

project(taps-demo
    VERSION 0.1.0
    DESCRIPTION "TAPS (Transport Services) Demo based on CTaps"
    LANGUAGES C
)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# CTaps als Subdirectory: ein Configure, gemeinsame FetchContent-Deps
# (libuv, picotls, picoquic). CTaps' eigene test/benchmark/examples-Targets
# bleiben deaktiviert, weil dort PROJECT_SOURCE_DIR != CMAKE_SOURCE_DIR gilt.
add_subdirectory(third_party/ctaps)
add_subdirectory(demo)
