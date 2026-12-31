#include <cmath>
#include <cstdio>

#include "board.hpp"
#include "build_date.hpp"
#include "configuration_menu.hpp"
#include "input_menu.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr float MIN_REFERENCE = 5.0f;
    constexpr float MAX_REFERENCE = 12.5f;

    // Limits of durations that can be set, in us
    constexpr float MIN_TIME         = 0.1f;
    constexpr float MIN_TRIGGER_TIME = 0.05f;  // DS1124 needs at least 40ns
    constexpr float MAX_TIME         = 1000.0f;

    std::string format_value(double value)
    {
        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%.3f", value);
        return buffer;
    }
}

ConfigurationMenu::ConfigurationMenu(Menu& calibration_menu):
    SimpleItemValueMenu(make_menu_items(), "Settings"), calibration_menu_(calibration_menu)
{
    timer_interval_us_ = 1000000; // 1Hz
    set_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> ConfigurationMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_BOARD_VERSION) = {"v       : Change board version", 18, ""};
    menu_items.at(MIP_REFERENCE)     = {"r       : Reference voltage of DACs (V)", 8, ""};
    menu_items.at(MIP_DAC_SETTLE)    = {"d       : Time for DAC voltage to settle (us)", 8, ""};
    menu_items.at(MIP_CHARGE)        = {"c       : Time to charge pixel (us)", 8, ""};
    menu_items.at(MIP_DISCONNECT)    = {"x       : Time to disconnect pixel (us)", 8, ""};
    menu_items.at(MIP_TRIGGER)       = {"t       : Duration of trigger (us)", 8, ""};
    menu_items.at(MIP_DELAY_SETTLE)  = {"s       : Time for delay lines to settle (us)", 8, ""};
    menu_items.at(MIP_DEFAULTS)      = {"D       : Restore default reference and times", 0, ""};
    menu_items.at(MIP_CALIBRATION)   = {"P       : Pixel calibration coefficients menu", 0, ""};
    menu_items.at(MIP_SAVE)          = {"Ctrl-w  : Save settings of this menu to flash", 0, ""};
    menu_items.at(MIP_EXIT)          = {"q       : Exit menu", 0, ""};
    menu_items.at(MIP_NOTE)          = {"Times are for pulsed mode only", 0, ""};
    return menu_items;
}

void ConfigurationMenu::set_values(bool draw)
{
    const auto& timings = board::event_timings();
    menu_items_[MIP_BOARD_VERSION].set_value(
        board::version() == board::Version::PROTOTYPE_64 ? "64 LED (Prototype)" : "256 LED");
    menu_items_[MIP_REFERENCE].set_value(format_value(board::dac_reference()));
    menu_items_[MIP_DAC_SETTLE].set_value(format_value(timings.dac_settle*0.001));
    menu_items_[MIP_CHARGE].set_value(format_value(timings.charge*0.001));
    menu_items_[MIP_DISCONNECT].set_value(format_value(timings.disconnect*0.001));
    menu_items_[MIP_TRIGGER].set_value(format_value(timings.trigger*0.001));
    menu_items_[MIP_DELAY_SETTLE].set_value(format_value(timings.delay_settle*0.001));
    if(draw) {
        for(int item = MIP_BOARD_VERSION; item <= MIP_DELAY_SETTLE; ++item) {
            draw_item_value(item);
        }
    }
}

void ConfigurationMenu::change_time(uint32_t& time_ns, float min_us, int iitem)
{
    float time_us = time_ns*0.001f;
    if(InplaceInputMenu::input_value_in_range(time_us, min_us, MAX_TIME, this, iitem, 8)) {
        time_ns = std::lround(time_us*1000);
    }
}

bool ConfigurationMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    board::EventTimings timings = board::event_timings();
    float reference = board::dac_reference();
    switch(key) {
    case 'v':
    case 'V':
        board::set_version(board::version() == board::Version::FULL_256
            ? board::Version::PROTOTYPE_64 : board::Version::FULL_256);
        break;
    case 'r':
    case 'R':
        InplaceInputMenu::input_value_in_range(reference, MIN_REFERENCE, MAX_REFERENCE,
            this, MIP_REFERENCE, 6);
        break;
    case 'd':
        change_time(timings.dac_settle, MIN_TIME, MIP_DAC_SETTLE);
        break;
    case 'c':
    case 'C':
        change_time(timings.charge, MIN_TIME, MIP_CHARGE);
        break;
    case 'x':
    case 'X':
        change_time(timings.disconnect, MIN_TIME, MIP_DISCONNECT);
        break;
    case 't':
    case 'T':
        change_time(timings.trigger, MIN_TRIGGER_TIME, MIP_TRIGGER);
        break;
    case 's':
    case 'S':
        change_time(timings.delay_settle, MIN_TIME, MIP_DELAY_SETTLE);
        break;
    case 'D':
        timings = board::EventTimings();
        reference = board::DEFAULT_DAC_REFERENCE;
        break;
    case 'P': // Upper case only, as for the test menus
        calibration_menu_.event_loop();
        this->redraw();
        return true;
    case 23: /* ctrl-w */
        save_state_with_popup(*this, this);
        return true;
    case 'q':
    case 'Q':
        return_code = 0;
        return false;
    default:
        if(key_count==1) {
            beep();
        }
        return true;
    }
    board::set_event_timings(timings);
    board::set_dac_reference(reference);
    set_values();
    return true;
}

bool ConfigurationMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    if(controller_is_connected) {
        set_heartbeat(!heartbeat_);
    }
    return true;
}

std::vector<int32_t> ConfigurationMenu::get_saved_state()
{
    // Reference is in mV, and times are in ns
    const auto& timings = board::event_timings();
    return { int32_t(board::version()), int32_t(std::lround(board::dac_reference()*1000)),
        int32_t(timings.dac_settle), int32_t(timings.charge), int32_t(timings.disconnect),
        int32_t(timings.trigger), int32_t(timings.delay_settle) };
}

bool ConfigurationMenu::set_saved_state(const std::vector<int32_t>& state)
{
    // At first only the version was saved
    if((state.size() != 1 and state.size() != 7)
        or (state[0] != int32_t(board::Version::FULL_256)
            and state[0] != int32_t(board::Version::PROTOTYPE_64))) {
        return false;
    }
    if(state.size() == 7) {
        if(state[1] < 1000*MIN_REFERENCE or state[1] > 1000*MAX_REFERENCE) {
            return false;
        }
        for(int i=2; i<7; ++i) {
            if(state[i] < 1000*MIN_TRIGGER_TIME or state[i] > 1000*MAX_TIME) {
                return false;
            }
        }
        board::EventTimings timings;
        timings.dac_settle = state[2];
        timings.charge = state[3];
        timings.disconnect = state[4];
        timings.trigger = state[5];
        timings.delay_settle = state[6];
        board::set_event_timings(timings);
        board::set_dac_reference(state[1]*0.001f);
    }
    board::set_version(board::Version(state[0]));
    set_values(false);
    return true;
}

int32_t ConfigurationMenu::get_version()
{
    return 0;
}

int32_t ConfigurationMenu::get_supplier_id()
{
    return 0x47464E43; // "CNFG"
}
