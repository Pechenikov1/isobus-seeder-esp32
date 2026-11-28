# Тестове на компютър:  cmake -S test/host -B build-host && cmake --build build-host && ctest --test-dir build-host
cmake_minimum_required(VERSION 3.16)
project(joystick_host_tests CXX)
set(CMAKE_CXX_STANDARD 17)
enable_testing()
set(MAIN "${CMAKE_CURRENT_LIST_DIR}/../../main")
add_executable(test_buttons test_buttons.cpp "${MAIN}/buttons.cpp")
target_include_directories(test_buttons PRIVATE "${MAIN}")
add_test(NAME buttons COMMAND test_buttons)
