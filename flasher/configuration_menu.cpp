#include <algorithm>
#include <cmath>
#include <cstdio>

#include "board.hpp"
#include "build_date.hpp"
#include "configuration_menu.hpp"
#include "event_player.hpp"
#include "event_sequence.hpp"
#include "input_menu.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr float MIN_REFERENCE = 5.0f;
    constexpr float MAX_REFERENCE = 12.5f;

    // Limits of durations that can be set, in ns
    constexpr int32_t MIN_TIME         = 100;
    constexpr int32_t MIN_TRIGGER_TIME = 50;   // DS1124 needs at least 40ns
    constexpr int32_t MAX_TIME         = 1000000;

    // Limits of SPI clock frequency, in kHz. The maximum is that of the DS1124.
    constexpr int32_t MIN_SPI_CLOCK = 300;
    constexpr int32_t MAX_SPI_CLOCK = 10000;

    std::string format_value(double value)
    {
        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%.3f", value);
        return buffer;
    }

    std::string format_time(uint32_t time_ns)
    {
        char buffer[20];
        if(time_ns < 1000) {
            snprintf(buffer, sizeof(buffer), "%u ns", unsigned(time_ns));
        } else if(time_ns < 1000000) {
            snprintf(buffer, sizeof(buffer), "%.3f us", time_ns*1e-3);
        } else {
            snprintf(buffer, sizeof(buffer), "%.3f ms", time_ns*1e-6);
        }
        return buffer;
    }

    std::string format_frequency(double frequency_hz)
    {
        char buffer[20];
        if(frequency_hz < 1e6) {
            snprintf(buffer, sizeof(buffer), "%.1f kHz", frequency_hz*1e-3);
        } else {
            snprintf(buffer, sizeof(buffer), "%.3f MHz", frequency_hz*1e-6);
        }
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
    menu_items.at(MIP_DAC_SETTLE)    = {"d       : Time for DAC voltage to settle", 10, ""};
    menu_items.at(MIP_CHARGE)        = {"c       : Time to charge pixel", 10, ""};
    menu_items.at(MIP_DISCONNECT)    = {"x       : Time to disconnect pixel", 10, ""};
    menu_items.at(MIP_TRIGGER)       = {"t       : Duration of trigger", 10, ""};
    menu_items.at(MIP_DELAY_SETTLE)  = {"l       : Time for delay lines to settle", 10, ""};
    menu_items.at(MIP_SPI_CLOCK)     = {"k       : SPI clock frequency of delay lines", 10, ""};
    menu_items.at(MIP_DEFAULTS)      = {"f       : Restore default reference, times and clock", 0, ""};
    menu_items.at(MIP_CALIBRATION)   = {"P       : Pixel calibration coefficients menu", 0, ""};
    menu_items.at(MIP_SAVE)          = {"Ctrl-w  : Save settings of this menu to flash", 0, ""};
    menu_items.at(MIP_EXIT)          = {"q       : Exit menu", 0, ""};
    menu_items.at(MIP_NOTE)          = {"Times and clock are for pulsed mode only", 0, ""};
    return menu_items;
}

void ConfigurationMenu::set_values(bool draw)
{
    const auto& timings = board::event_timings();
    menu_items_[MIP_BOARD_VERSION].set_value(
        board::version() == board::Version::PROTOTYPE_64 ? "64 LED (Prototype)" : "256 LED");
    menu_items_[MIP_REFERENCE].set_value(format_value(board::dac_reference()));
    menu_items_[MIP_DAC_SETTLE].set_value(format_time(timings.dac_settle));
    menu_items_[MIP_CHARGE].set_value(format_time(timings.charge));
    menu_items_[MIP_DISCONNECT].set_value(format_time(timings.disconnect));
    menu_items_[MIP_TRIGGER].set_value(format_time(timings.trigger));
    menu_items_[MIP_DELAY_SETTLE].set_value(format_time(timings.delay_settle));
    // The frequency that is really used, as it is limited by the clock of the Pico
    const uint32_t clock_hz = EventPlayer::clock_hz();
    menu_items_[MIP_SPI_CLOCK].set_value(format_frequency(
        double(clock_hz)/SerialTiming(timings.spi_clock_khz, clock_hz).period()));
    if(draw) {
        for(int item = MIP_BOARD_VERSION; item <= MIP_SPI_CLOCK; ++item) {
            draw_item_value(item);
        }
    }
}

void ConfigurationMenu::change_time(uint32_t& time_ns, int32_t min_ns, int iitem)
{
    // Times are rounded to 1ns, so allow for this in the limits
    float time = 0;
    if(InplaceInputMenu::input_time_in_range(time, (min_ns - 0.4f)*1e-9f,
            (MAX_TIME + 0.4f)*1e-9f, this, iitem, 10, /* default_is_us= */ true)) {
        time_ns = std::lround(time*1e9);
    }
}

bool ConfigurationMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    board::EventTimings timings = board::event_timings();
    float reference = board::dac_reference();
    switch(key) {
    case 'v':
        board::set_version(board::version() == board::Version::FULL_256
            ? board::Version::PROTOTYPE_64 : board::Version::FULL_256);
        break;
    case 'r':
        InplaceInputMenu::input_value_in_range(reference, MIN_REFERENCE, MAX_REFERENCE,
            this, MIP_REFERENCE, 6);
        break;
    case 'd':
        change_time(timings.dac_settle, MIN_TIME, MIP_DAC_SETTLE);
        break;
    case 'c':
        change_time(timings.charge, MIN_TIME, MIP_CHARGE);
        break;
    case 'x':
        change_time(timings.disconnect, MIN_TIME, MIP_DISCONNECT);
        break;
    case 't':
        change_time(timings.trigger, MIN_TRIGGER_TIME, MIP_TRIGGER);
        break;
    case 'l':
        change_time(timings.delay_settle, MIN_TIME, MIP_DELAY_SETTLE);
        break;
    case 'k': {
        // Any frequency is accepted, and limited to the range that is possible
        float frequency = 0;
        if(InplaceInputMenu::input_frequency_in_range(frequency, 0, 1e30f, this,
                MIP_SPI_CLOCK, 10)) {
            timings.spi_clock_khz = std::lround(std::clamp(frequency*1e-3f,
                float(MIN_SPI_CLOCK), float(MAX_SPI_CLOCK)));
        }
        break;
    }
    case 'f':
        timings = board::EventTimings();
        reference = board::DEFAULT_DAC_REFERENCE;
        break;
    case 'P':
        calibration_menu_.event_loop();
        this->redraw();
        return true;
    case 23: /* ctrl-w */
        save_state_with_popup(*this, this);
        return true;
    case 'q':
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
    // Reference is in mV, and times are in ns, and SPI clock is in kHz
    const auto& timings = board::event_timings();
    return { int32_t(board::version()), int32_t(std::lround(board::dac_reference()*1000)),
        int32_t(timings.dac_settle), int32_t(timings.charge), int32_t(timings.disconnect),
        int32_t(timings.trigger), int32_t(timings.delay_settle),
        int32_t(timings.spi_clock_khz) };
}

bool ConfigurationMenu::set_saved_state(const std::vector<int32_t>& state)
{
    // At first only the version was saved, and then all but the SPI clock
    if((state.size() != 1 and state.size() != 7 and state.size() != 8)
        or (state[0] != int32_t(board::Version::FULL_256)
            and state[0] != int32_t(board::Version::PROTOTYPE_64))) {
        return false;
    }
    if(state.size() >= 7) {
        if(state[1] < 1000*MIN_REFERENCE or state[1] > 1000*MAX_REFERENCE) {
            return false;
        }
        for(int i=2; i<7; ++i) {
            if(state[i] < MIN_TRIGGER_TIME or state[i] > MAX_TIME) {
                return false;
            }
        }
        if(state.size() == 8 and (state[7] < MIN_SPI_CLOCK or state[7] > MAX_SPI_CLOCK)) {
            return false;
        }
        board::EventTimings timings;
        timings.dac_settle = state[2];
        timings.charge = state[3];
        timings.disconnect = state[4];
        timings.trigger = state[5];
        timings.delay_settle = state[6];
        if(state.size() == 8) {
            timings.spi_clock_khz = state[7];
        }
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
