#include <string>
#include <vector>

#include <cstring>
#include <cstdio>
#include <cctype>

#include <pico/stdlib.h>
#include <hardware/adc.h>

#include "flasher.hpp"
#include "board.hpp"
#include "build_date.hpp"
#include "menu.hpp"
#include "main_menu.hpp"
#include "event_generators.hpp"
#include "event_dispatcher.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

int main()
{
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    gpio_put(PICO_DEFAULT_LED_PIN, 1);

    adc_init();
    adc_set_temp_sensor_enabled(true);
    adc_select_input(4);

    board::init();

    stdio_init_all();

    // EventDispatcher::instance().start_dispatcher();

    static MainMenu menu; // Static as it is large compared to the 2kB stack
    // SingleLEDEventGenerator menu;
    // EventDispatcher::instance().register_event_generator(&menu);
    menu.event_loop();
    return 0;
}
