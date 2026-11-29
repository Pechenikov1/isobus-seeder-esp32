# AUX-N джойстик за ISOBUS (ESP32-S3, THT платката) – ESP-IDF 5.x
cmake_minimum_required(VERSION 3.16)

set(PROJECT_VER "0.2.0")

# Общият протокол на джойстика (директен режим)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(aux_n_joystick)
