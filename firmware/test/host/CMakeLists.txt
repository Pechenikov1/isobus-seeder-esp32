# Тестове на компютър (Linux/Windows/macOS) – без ESP32 и без CAN.
#   cmake -S test/host -B build-host && cmake --build build-host && ctest --test-dir build-host --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(seeder_host_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
set(MAIN "${ROOT}/main")
enable_testing()

add_executable(test_logic test_logic.cpp "${MAIN}/logic/seeder_logic.cpp")
target_include_directories(test_logic PRIVATE "${MAIN}/logic")
add_test(NAME logic COMMAND test_logic)

add_executable(test_ui test_ui.cpp "${MAIN}/ui/texts.cpp" "${MAIN}/ui/vt_screen.cpp" "${MAIN}/logic/seeder_logic.cpp")
target_include_directories(test_ui PRIVATE "${MAIN}")
add_test(NAME ui COMMAND test_ui)

add_executable(test_speed test_speed.cpp "${MAIN}/logic/speed_select.cpp" "${MAIN}/logic/seeder_logic.cpp")
target_include_directories(test_speed PRIVATE "${MAIN}/logic")
add_test(NAME speed COMMAND test_speed)

add_executable(test_aux test_aux.cpp "${MAIN}/ui/aux_functions.cpp")
target_include_directories(test_aux PRIVATE "${MAIN}")
add_test(NAME aux COMMAND test_aux)

add_executable(test_direct_joystick test_direct_joystick.cpp "${MAIN}/ui/direct_joystick.cpp")
target_include_directories(test_direct_joystick PRIVATE "${MAIN}" "${ROOT}/../common/joystick_protocol/include")
add_test(NAME direct_joystick COMMAND test_direct_joystick)

# DDOP/DM1 и проверката на VT пуловете използват AgIsoStack++ (tools/setup_agisostack.sh)
set(AGISO "${ROOT}/components/agisostack/AgIsoStack-plus-plus")
if(EXISTS "${AGISO}/isobus/src")
  find_package(Threads REQUIRED)
  file(GLOB AGISO_SRC "${AGISO}/isobus/src/*.cpp" "${AGISO}/utility/src/*.cpp")
  add_library(agiso_host STATIC ${AGISO_SRC} "${AGISO}/hardware_integration/src/can_hardware_interface.cpp")
  target_include_directories(agiso_host PUBLIC "${AGISO}/isobus/include" "${AGISO}/utility/include" "${AGISO}/hardware_integration/include")
  target_link_libraries(agiso_host PUBLIC Threads::Threads)

  add_executable(test_ddop test_ddop.cpp "${MAIN}/isobus/tc_link.cpp" "${MAIN}/isobus/dm1.cpp")
  target_include_directories(test_ddop PRIVATE "${MAIN}")
  target_link_libraries(test_ddop PRIVATE agiso_host)
  add_test(NAME ddop COMMAND test_ddop)

  add_executable(iop_check iop_check.cpp)
  target_link_libraries(iop_check PRIVATE agiso_host)
  add_test(NAME pool_bg COMMAND iop_check "${MAIN}/pool/object_pool_bg.iop")
  add_test(NAME pool_en COMMAND iop_check "${MAIN}/pool/object_pool_en.iop")
else()
  message(WARNING "AgIsoStack++ липсва – пропускат се тестовете на DDOP и VT пула. Пуснете tools/setup_agisostack.sh")
endif()
