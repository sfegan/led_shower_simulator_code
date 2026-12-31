# Code shared with the led_array project: the terminal menu system and storage
# of settings in flash. Nothing here should depend on the flasher board.
#
# This is an INTERFACE library, like those of the Pico SDK, so the sources are
# compiled as part of each executable that links to it.

add_library(menu_common INTERFACE)

target_sources(menu_common INTERFACE
        ${CMAKE_CURRENT_LIST_DIR}/build_date.cpp
        ${CMAKE_CURRENT_LIST_DIR}/ignore_input_popup.cpp
        ${CMAKE_CURRENT_LIST_DIR}/input_menu.cpp
        ${CMAKE_CURRENT_LIST_DIR}/menu.cpp
        ${CMAKE_CURRENT_LIST_DIR}/menu_event_loop.cpp
        ${CMAKE_CURRENT_LIST_DIR}/popup_menu.cpp
        ${CMAKE_CURRENT_LIST_DIR}/reboot_menu.cpp
        ${CMAKE_CURRENT_LIST_DIR}/save_popup.cpp
        ${CMAKE_CURRENT_LIST_DIR}/saved_state.cpp
        ${CMAKE_CURRENT_LIST_DIR}/sub_menu.cpp)

target_include_directories(menu_common INTERFACE ${CMAKE_CURRENT_LIST_DIR})

target_link_libraries(menu_common INTERFACE
        pico_stdlib pico_flash hardware_flash hardware_sync hardware_watchdog)
