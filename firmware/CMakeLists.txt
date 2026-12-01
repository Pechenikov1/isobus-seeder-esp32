# ISOBUS контролер за пневматична сеялка (ESP32-S3, ESP-IDF 5.x)
cmake_minimum_required(VERSION 3.16)

set(PROJECT_VER "0.4.7")

# Общият протокол на джойстика (директен режим)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(isobus_seeder_bg)
