#include <algorithm>
#include <cmath>
#include <cstdio>

#include "board.hpp"
#include "build_date.hpp"
#include "event_dispatcher.hpp"
#include "input_menu.hpp"
#include "pixel_keys.hpp"
#include "burst_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr float MIN_TRIGGER_TIME = 40;   // ns, required by DS1124
    constexpr float MAX_TRIGGER_TIME = 1000;
    constexpr int MAX_PULSES = 999999999;

    std::string format_time(double seconds)
    {
        char buffer[20];
        if(seconds < 1e-6) {
            snprintf(buffer, sizeof(buffer), "%.1f ns", seconds*1e9);
        } else if(seconds < 1e-3) {
            snprintf(buffer, sizeof(buffer), "%.3f us", seconds*1e6);
        } else if(seconds < 1) {
            snprintf(buffer, sizeof(buffer), "%.3f ms", seconds*1e3);
        } else {
            snprintf(buffer, sizeof(buffer), "%.3f s", seconds);
        }
        return buffer;
    }
}

BurstMenu::BurstMenu():
    EventMenu(make_menu_items(), "Burst pulse mode", { MIP_SCALE, MIP_TRIM, MIP_FREQUENCY })
{
    frequency_ = 1000;
    set_setting_values(false);
    set_progress_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> BurstMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_EVENTS)     = {"Number of pulses", 21, ""};
    menu_items.at(MIP_GAPS)       = {"Gaps, when pulses were not ready in time", 10, ""};
    menu_items.at(MIP_MAX_RATE)   = {"Maximum frequency", 11, ""};
    menu_items.at(MIP_VDIST)      = {"VDIST calculated from DACs (V)", 6, ""};

    menu_items.at(MIP_ROWCOL)     = {"Cursors : Change column & row", 3, ""};
    menu_items.at(MIP_INTENSITY)  = {"</m/>   : Intensity (MAIN DAC)", 3, ""};
    menu_items.at(MIP_SCALE)      = {"s       : SCALE DAC (VREF)", 3, ""};
    menu_items.at(MIP_TRIM)       = {"t       : TRIM DAC (VTRIM)", 3, ""};
    menu_items.at(MIP_TRIGGER)    = {"x       : Duration of trigger (ns)", 6, ""};
    menu_items.at(MIP_FREQUENCY)  = {"-/f/+   : Frequency, e.g. 200, 20k, 2M", 12, ""};
    menu_items.at(MIP_PERIOD)     = {"p       : Period, e.g. 500n, 10u, 2m", 10, ""};
    menu_items.at(MIP_NUM_PULSES) = {"n       : Number of pulses, 0 if continuous", 10, ""};
    menu_items.at(MIP_DROP_DAC_ENABLE) = {"V       : Disconnect VDIST during trigger", 4, ""};
    menu_items.at(MIP_DELAY)      = {"D       : Delay line, 0 to 255", 3, ""};
    menu_items.at(MIP_RUN)        = {"E       : Start / stop pulses", 4, ""};
    menu_items.at(MIP_SAVE)       = {"Ctrl-w  : Save settings of this menu to flash", 0, ""};
    menu_items.at(MIP_EXIT)       = {"q       : Stop pulses and exit menu", 0, ""};
    return menu_items;
}

void BurstMenu::set_progress_values(bool draw)
{
    std::string num_events = num_events_;
    if(settings_.num_pulses > 0 and num_events_ != "-") {
        num_events += " / " + std::to_string(settings_.num_pulses);
    }
    menu_items_[MIP_EVENTS].set_value(num_events);
    menu_items_[MIP_GAPS].set_value(num_gaps_);
    menu_items_[MIP_RUN].set_onoff(running_);
    if(draw) {
        for(auto item : { MIP_EVENTS, MIP_GAPS, MIP_RUN }) {
            draw_item_value(item);
        }
    }
}

void BurstMenu::set_setting_values(bool draw)
{
    // The period is a whole number of clock cycles, so differs a little from that
    // expected from the frequency
    const uint32_t clock_hz = EventPlayer::clock_hz();
    const double period = double(BurstGenerator::period(frequency_, clock_hz))/clock_hz;
    menu_items_[MIP_MAX_RATE].set_value(format_rate(max_rate()));
    menu_items_[MIP_PERIOD].set_value(format_time(period));
    menu_items_[MIP_VDIST].set_value(vdist(settings_.intensity));
    menu_items_[MIP_ROWCOL].set_value(pixel_name(settings_.row, settings_.col));
    menu_items_[MIP_INTENSITY].set_value(std::to_string(settings_.intensity));
    menu_items_[MIP_SCALE].set_value(std::to_string(scale_));
    menu_items_[MIP_TRIM].set_value(std::to_string(trim_));
    menu_items_[MIP_TRIGGER].set_value(format_value("%.0f", settings_.trigger_time_ns));
    menu_items_[MIP_FREQUENCY].set_value(frequency());
    menu_items_[MIP_NUM_PULSES].set_value(settings_.num_pulses > 0 ?
        std::to_string(settings_.num_pulses) : "continuous");
    menu_items_[MIP_DROP_DAC_ENABLE].set_onoff(settings_.drop_dac_enable);
    menu_items_[MIP_DELAY].set_value(std::to_string(settings_.delay));
    if(draw) {
        for(int item = MIP_MAX_RATE; item < MIP_RUN; ++item) {
            if(item != MIP_EMPTY_LINE) {
                draw_item_value(item);
            }
        }
    }
}

void BurstMenu::set_first_pixel(int row, int col)
{
    settings_.row = row;
    settings_.col = col;
}

void BurstMenu::limit_settings()
{
    settings_.intensity = std::min(settings_.intensity, max_main_dac());
}

uint64_t BurstMenu::min_interval(uint32_t clock_hz) const
{
    return BurstGenerator::min_period(settings_, clock_hz);
}

void BurstMenu::start_dispatcher(uint32_t clock_hz, uint64_t min_interval, uint32_t seed)
{
    generator_.configure(settings_, frequency_);
    EventDispatcher::instance().start(&generator_, scale_, trim_);
}

EventMenu::KeyResult BurstMenu::process_setting_key(int key, int key_count)
{
    if(process_pixel_keys(settings_.row, settings_.col, key, key_count)) {
        board::select_pixel(settings_.row, settings_.col);
        return KEY_ACCEPTED;
    }

    const int step = key_count >= 15 ? 5 : 1;
    switch(key) {
    case '<':
        decrease_value_in_range(settings_.intensity, 0, step, key_count==1);
        return KEY_ACCEPTED;
    case '>':
        increase_value_in_range(settings_.intensity, max_main_dac(), step, key_count==1);
        return KEY_ACCEPTED;
    case 'm':
    case 'M':
        InplaceInputMenu::input_value_in_range(settings_.intensity, 0, max_main_dac(),
            this, MIP_INTENSITY, 3);
        return KEY_ACCEPTED;
    case 'x':
    case 'X':
        InplaceInputMenu::input_value_in_range(settings_.trigger_time_ns, MIN_TRIGGER_TIME,
            MAX_TRIGGER_TIME, this, MIP_TRIGGER, 6);
        return KEY_ACCEPTED;
    case 'n':
    case 'N':
        InplaceInputMenu::input_value_in_range(settings_.num_pulses, 0, MAX_PULSES,
            this, MIP_NUM_PULSES, 9);
        return KEY_ACCEPTED;
    case 'p':
    case 'P':
        {
            // The frequency is what is kept, and the period shown is calculated from it
            const uint32_t clock_hz = EventPlayer::clock_hz();
            const double min_period = double(min_interval(clock_hz))/clock_hz;
            float period = 1/frequency_;
            if(InplaceInputMenu::input_time_in_range(period, 0.9999*min_period,
                    1/MIN_FREQUENCY, this, MIP_PERIOD, 10)) {
                frequency_ = 1/period;
            }
        }
        return KEY_ACCEPTED;
    case 'V':
        settings_.drop_dac_enable = not settings_.drop_dac_enable;
        return KEY_ACCEPTED;
    case 'D':
        InplaceInputMenu::input_value_in_range(settings_.delay, 0, 255, this, MIP_DELAY, 3);
        return KEY_ACCEPTED;
    case 'd':
        return KEY_REFUSED; // Always periodic, unlike other modes
    default:
        return KEY_UNKNOWN;
    }
}

std::vector<int32_t> BurstMenu::get_saved_state()
{
    // Frequency is stored in Hz and mHz, since it can be large
    const double whole = std::floor(double(frequency_));
    return { settings_.intensity, scale_, trim_,
        int32_t(std::lround(settings_.trigger_time_ns)), settings_.num_pulses,
        int32_t(whole), int32_t(std::lround((frequency_ - whole)*1000)),
        settings_.drop_dac_enable, settings_.delay };
}

bool BurstMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 9 or state[3] < MIN_TRIGGER_TIME or state[3] > MAX_TRIGGER_TIME
            or state[4] < 0 or state[4] > MAX_PULSES or state[5] < 0 or state[6] < 0
            or state[8] < 0 or state[8] > 255) {
        return false;
    }
    for(int i=0; i<3; ++i) {
        if(state[i] < 0 or state[i] > 255) {
            return false;
        }
    }
    settings_.intensity = state[0];
    scale_ = state[1];
    trim_ = state[2];
    settings_.trigger_time_ns = state[3];
    settings_.num_pulses = state[4];
    frequency_ = state[5] + state[6]*0.001;
    settings_.drop_dac_enable = state[7] != 0;
    settings_.delay = state[8];
    apply_limits();
    set_setting_values(false);
    return true;
}

int32_t BurstMenu::get_version()
{
    return 1; // 1: added disconnection during trigger, and delay line
}

int32_t BurstMenu::get_supplier_id()
{
    return 0x54535242; // "BRST"
}
