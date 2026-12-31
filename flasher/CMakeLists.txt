add_executable(flasher)

pico_generate_pio_header(flasher ${CMAKE_CURRENT_LIST_DIR}/event_player.pio)

target_sources(flasher PRIVATE flasher.cpp
        board.cpp
        burst_generator.cpp
        burst_menu.cpp
        calibration_menu.cpp
        calibration_table.cpp
        charge_test_generator.cpp
        charge_test_menu.cpp
        configuration_menu.cpp
        dc_calibration_menu.cpp
        dc_level_menu.cpp
        dc_ramp_menu.cpp
        engineering_menu.cpp
        event_dispatcher.cpp
        event_menu.cpp
        event_player.cpp
        event_sequence.cpp
        interval_generator.cpp
        keypress_menu.cpp
        main_menu.cpp
        muon_generator.cpp
        muon_menu.cpp
        pixel_keys.cpp
        random.cpp
        single_led_generator.cpp
        single_led_menu.cpp
        spi_test_menu.cpp
        two_led_generator.cpp
        two_led_menu.cpp)

# pull in common dependencies
target_link_libraries(flasher PRIVATE
        menu_common pico_stdlib pico_multicore pico_sync pico_rand hardware_pio hardware_dma hardware_adc)
target_compile_definitions(flasher PRIVATE)

# create map/bin/hex file etc.
pico_add_extra_outputs(flasher)

# add url via pico_set_program_url
flasher_auto_set_url(flasher)

pico_enable_stdio_usb(flasher 1)
pico_enable_stdio_uart(flasher 0)

