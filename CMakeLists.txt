cmake_minimum_required(VERSION 3.16)

file(GLOB HUE_STRIP_TABLE_SRCS ${CMAKE_CURRENT_LIST_DIR}/src/profiles/generated_table_*.cpp
                                ${CMAKE_CURRENT_LIST_DIR}/src/profiles/generated_dimgrid_*.cpp
                                ${CMAKE_CURRENT_LIST_DIR}/src/profiles/generated_gradients_*.cpp)
set(HUE_STRIP_PORTABLE_SRCS
    src/protocol/protocol.cpp
    src/color/color_engine.cpp
    src/color/table_engine.cpp
    src/color/dimgrid_engine.cpp
    src/core/strip.cpp
    src/profiles/generated_profiles.cpp
    ${HUE_STRIP_TABLE_SRCS})

if(ESP_PLATFORM)
    # ESP-IDF component
    idf_component_register(
        SRCS ${HUE_STRIP_PORTABLE_SRCS} src/transport/esp32_rmt_transport.cpp
        INCLUDE_DIRS include
        REQUIRES esp_driver_rmt esp_driver_gpio
        PRIV_REQUIRES esp_timer esp_rom)
    return()
endif()

project(hue_digital_strip VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(hue_digital_strip ${HUE_STRIP_PORTABLE_SRCS})
target_include_directories(hue_digital_strip PUBLIC include)
target_compile_options(hue_digital_strip PRIVATE -Wall -Wextra -Wpedantic -Werror)

option(HUE_STRIP_TESTS "Build host tests" ON)
if(HUE_STRIP_TESTS)
    enable_testing()
    add_executable(hue_strip_tests tests/test_main.cpp)
    target_include_directories(hue_strip_tests PRIVATE tests)
    target_link_libraries(hue_strip_tests PRIVATE hue_digital_strip)
    target_compile_options(hue_strip_tests PRIVATE -Wall -Wextra -Werror)
    if(NOT MSVC)
        target_compile_options(hue_strip_tests PRIVATE -fsanitize=address,undefined)
        target_link_options(hue_strip_tests PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME hue_strip_tests COMMAND hue_strip_tests)

    add_executable(host_raw examples/host_raw/main.cpp)
    target_link_libraries(host_raw PRIVATE hue_digital_strip)
endif()
