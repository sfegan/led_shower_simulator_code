# Tests that run on a computer, without the Pico SDK or a Pico:
#
#   cmake -S tests -B build/tests
#   make -C build/tests -j4
#   ctest --test-dir build/tests -j4 --output-on-failure

cmake_minimum_required(VERSION 3.12)
project(flasher_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
enable_testing()

set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
set(FLASHER ${CMAKE_CURRENT_LIST_DIR}/../flasher)

# Fault detection, and no warnings from the very compact test code
set(TEST_OPTIONS -g -fsanitize=address,undefined -w)

# All of the firmware, with replacements for the SDK that simulate time, the
# keyboard, GPIOs and flash, but do nothing when events are started
file(GLOB FIRMWARE_SOURCES CONFIGURE_DEPENDS ${COMMON}/*.cpp ${FLASHER}/*.cpp)
list(FILTER FIRMWARE_SOURCES EXCLUDE REGEX "/(event_player|flasher)\\.cpp$")
add_library(firmware STATIC ${FIRMWARE_SOURCES} event_player_stub.cpp)
target_include_directories(firmware PUBLIC fake_pico ${COMMON} ${FLASHER})
target_compile_options(firmware PUBLIC ${TEST_OPTIONS})
target_link_options(firmware PUBLIC -fsanitize=address,undefined)

foreach(TEST board ramp fixed_level storage_and_input calibration_scan pixel_keys
        event_sequence two_led_generator charge_test burst muon_generator
        calibration menu_keys)
    add_executable(${TEST}_test ${TEST}_test.cpp)
    target_link_libraries(${TEST}_test firmware)
    add_test(NAME ${TEST} COMMAND ${TEST}_test)
endforeach()

# The real event player, with a model of the DMA and PIO
add_executable(event_player_test event_player_test.cpp ${FLASHER}/event_player.cpp
        ${COMMON}/build_date.cpp)
target_include_directories(event_player_test PRIVATE fake_dma ${COMMON} ${FLASHER})
target_compile_options(event_player_test PRIVATE -O2 -w)
add_test(NAME event_player COMMAND event_player_test)

# Tests using the emulator. Each has its own copy, since they write files next to it
add_subdirectory(../emulator emulator)
find_program(PYTHON3 python3)
if(PYTHON3)
    foreach(TEST emulator events single_led two_led settings_menu charge_menu burst_menu muon_menu
            calibration_menu)
        add_custom_target(${TEST}_copy ALL DEPENDS flasher_emulator
            COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:flasher_emulator> ${CMAKE_BINARY_DIR}/${TEST}_emulator)
        add_test(NAME ${TEST} COMMAND ${PYTHON3} ${CMAKE_CURRENT_LIST_DIR}/${TEST}_test.py
            ${CMAKE_BINARY_DIR}/${TEST}_emulator)
    endforeach()
endif()
