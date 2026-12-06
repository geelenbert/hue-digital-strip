cmake_minimum_required(VERSION 3.16)
# Use this checkout of hue-digital-strip as an ESP-IDF component.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../..")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(hue_strip_raw_example)
