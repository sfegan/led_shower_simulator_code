# Emulator, to run the firmware in a terminal on a computer. This is a separate
# project from the firmware, and does not need the Pico SDK:
#
#   cmake -S emulator -B build/emulator
#   make -C build/emulator
#   build/emulator/flasher_emulator

cmake_minimum_required(VERSION 3.12)
project(flasher_emulator CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
set(FLASHER ${CMAKE_CURRENT_LIST_DIR}/../flasher)

# All of the firmware except for the event player, which needs the PIO and DMA and
# has its own version here
file(GLOB FIRMWARE_SOURCES CONFIGURE_DEPENDS ${COMMON}/*.cpp ${FLASHER}/*.cpp)
list(FILTER FIRMWARE_SOURCES EXCLUDE REGEX "/event_player\\.cpp$")

add_executable(flasher_emulator ${FIRMWARE_SOURCES}
        pico_emulator.cpp board_model.cpp event_player_emulator.cpp)
find_package(Threads REQUIRED)
target_link_libraries(flasher_emulator PRIVATE Threads::Threads)
target_include_directories(flasher_emulator PRIVATE include . ${COMMON} ${FLASHER})
target_compile_definitions(flasher_emulator PRIVATE FLASHER_EMULATOR)
target_compile_options(flasher_emulator PRIVATE -Wall -Wno-format -Wno-deprecated-declarations)

# The emulator has its own main(), which calls that of the firmware
set_source_files_properties(${FLASHER}/flasher.cpp PROPERTIES
        COMPILE_DEFINITIONS main=firmware_main)
