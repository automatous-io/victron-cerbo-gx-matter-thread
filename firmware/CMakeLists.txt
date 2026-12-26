# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "ESP_MATTER_PATH is not set. Build in the dev container, or export esp-matter first")
endif()

if(NOT "${IDF_TARGET}" STREQUAL "esp32c6" AND NOT "${IDF_TARGET}" STREQUAL "")
    message(FATAL_ERROR "Unsupported IDF_TARGET: this firmware targets the XIAO ESP32-C6 only")
endif()

# Firmware version. Raise both for every release, and the version in setup.html.
# PROJECT_VER_NUMBER is major * 10000 + minor * 100 + patch.
set(PROJECT_VER "0.1.2")
set(PROJECT_VER_NUMBER 102)

set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})
set(MATTER_SDK_PATH ${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

set(EXTRA_COMPONENT_DIRS
    "${MATTER_SDK_PATH}/config/esp32/components"
    "${ESP_MATTER_PATH}/components")

project(cerbo-gx-bridge)

idf_build_set_property(CXX_COMPILE_OPTIONS "-std=gnu++17;-Os;-DCHIP_HAVE_CONFIG_H;-Wno-overloaded-virtual" APPEND)
idf_build_set_property(C_COMPILE_OPTIONS "-Os" APPEND)
# For RISCV chips, project_include.cmake sets -Wno-format, but does not clear various
# flags that depend on -Wformat
idf_build_set_property(COMPILE_OPTIONS "-Wno-format-nonliteral;-Wno-format-security" APPEND)
