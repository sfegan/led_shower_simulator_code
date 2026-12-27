#include <algorithm>
#include <cmath>

#include "board.hpp"
#include "build_date.hpp"
#include "input_menu.hpp"
#include "pixel_keys.hpp"
#include "single_led_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

SingleLEDMenu::SingleLEDMenu():
    EventMenu(make_menu_items(), "Single LED events", { MIP_SCALE, MIP_TRIM, MIP_FREQUENCY })
{
    set_setting_values(false);
    set_progress_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> SingleLEDMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_EVENTS)         = {"Number of events", 10, ""};
    menu_items.at(MIP_RATE)           = {"Average rate since start", 11, ""};
    menu_items.at(MIP_GAPS)           = {"Gaps, when events were not ready in time", 10, ""};
    menu_items.at(MIP_MAX_RATE)       = {"Maximum rate of board with these settings", 11, ""};
    menu_items.at(MIP_VDIST)          = {"VDIST for the intensity, or range of them (V)", 15, ""};

    menu_items.at(MIP_PIXEL_MODE)     = {"p       : Pixel, fixed, random or in sequence", 8, ""};
    menu_items.at(MIP_ROWCOL)         = {"Cursors : Change column & row of fixed pixel", 3, ""};
    menu_items.at(MIP_INTENSITY_MODE) = {"i       : Intensity, fixed or random", 6, ""};
    menu_items.at(MIP_INTENSITY)      = {"</m/>   : Fixed intensity (MAIN DAC)", 3, ""};
    menu_items.at(MIP_MIN_INTENSITY)  = {"a       : Minimum of random intensities", 3, ""};
    menu_items.at(MIP_MAX_INTENSITY)  = {"b       : Maximum of random intensities", 3, ""};
    menu_items.at(MIP_SCALE)          = {"s       : SCALE DAC (VREF)", 3, ""};
    menu_items.at(MIP_TRIM)           = {"t       : TRIM DAC (VTRIM)", 3, ""};
    menu_items.at(MIP_TIMING_MODE)    = {"d       : Time between events, periodic or Poisson", 8, ""};
    menu_items.at(MIP_FREQUENCY)      = {"-/f/+   : Average frequency (enter in Hz)", 11, ""};
    menu_items.at(MIP_RUN)            = {"E       : Start / stop events", 4, ""};
    menu_items.at(MIP_EXIT)           = {"q       : Stop events and exit menu", 0, ""};
    return menu_items;
}

void SingleLEDMenu::set_progress_values(bool draw)
{
    menu_items_[MIP_EVENTS].set_value(num_events_);
    menu_items_[MIP_RATE].set_value(average_rate_);
    menu_items_[MIP_GAPS].set_value(num_gaps_);
    menu_items_[MIP_RUN].set_onoff(running_);
    if(draw) {
        for(auto item : { MIP_EVENTS, MIP_RATE, MIP_GAPS, MIP_RUN }) {
            draw_item_value(item);
        }
    }
}

void SingleLEDMenu::set_setting_values(bool draw)
{
    // Settings that are not used are not shown
    bool random = settings_.random_intensity;
    menu_items_[MIP_MAX_RATE].set_value(format_rate(max_rate()));
    menu_items_[MIP_VDIST].set_value(random ?
        vdist(settings_.min_intensity) + " / " + vdist(settings_.max_intensity) :
        vdist(settings_.intensity));
    menu_items_[MIP_PIXEL_MODE].set_value(mode_name(settings_.pixel_mode));
    menu_items_[MIP_ROWCOL].set_value(settings_.pixel_mode == PixelMode::FIXED ?
        pixel_name(settings_.pixel.row, settings_.pixel.col) : "--");
    menu_items_[MIP_INTENSITY_MODE].set_value(random ? "random" : "fixed");
    menu_items_[MIP_INTENSITY].set_value(
        random ? "--" : std::to_string(settings_.intensity));
    menu_items_[MIP_MIN_INTENSITY].set_value(
        random ? std::to_string(settings_.min_intensity) : "--");
    menu_items_[MIP_MAX_INTENSITY].set_value(
        random ? std::to_string(settings_.max_intensity) : "--");
    menu_items_[MIP_SCALE].set_value(std::to_string(scale_));
    menu_items_[MIP_TRIM].set_value(std::to_string(trim_));
    menu_items_[MIP_TIMING_MODE].set_value(poisson_ ? "Poisson" : "periodic");
    menu_items_[MIP_FREQUENCY].set_value(frequency());
    if(draw) {
        for(int item = MIP_MAX_RATE; item < MIP_RUN; ++item) {
            if(item != MIP_EMPTY_LINE) {
                draw_item_value(item);
            }
        }
    }
}

void SingleLEDMenu::set_first_pixel(int row, int col)
{
    settings_.pixel = { row, col };
}

void SingleLEDMenu::limit_settings()
{
    int max_main = max_main_dac();
    settings_.intensity = std::min(settings_.intensity, max_main);
    settings_.max_intensity = std::min(settings_.max_intensity, max_main);
    settings_.min_intensity = std::min(settings_.min_intensity, settings_.max_intensity);
}

EventCost SingleLEDMenu::event_cost() const
{
    EventCost cost;
    cost.dac_before = settings_.random_intensity;
    return cost;
}

EventGenerator& SingleLEDMenu::configure_generator(uint32_t clock_hz,
    uint64_t min_interval, uint32_t seed)
{
    generator_.configure(settings_, seed);
    generator_.intervals().configure(poisson_, frequency_, clock_hz, min_interval);
    return generator_;
}

EventMenu::KeyResult SingleLEDMenu::process_setting_key(int key, int key_count)
{
    if(settings_.pixel_mode == PixelMode::FIXED
            and process_pixel_keys(settings_.pixel.row, settings_.pixel.col, key, key_count)) {
        board::select_pixel(settings_.pixel.row, settings_.pixel.col);
        return KEY_ACCEPTED;
    }

    int step = key_count >= 15 ? 5 : 1;
    switch(key) {
    case 'p':
    case 'P':
        switch(settings_.pixel_mode) {
        case PixelMode::FIXED:  settings_.pixel_mode = PixelMode::RANDOM;   break;
        case PixelMode::RANDOM: settings_.pixel_mode = PixelMode::SEQUENCE; break;
        default:                settings_.pixel_mode = PixelMode::FIXED;    break;
        }
        return KEY_ACCEPTED;
    case 'i':
    case 'I':
        settings_.random_intensity = !settings_.random_intensity;
        return KEY_ACCEPTED;
    case '<':
    case '>':
    case 'm':
    case 'M':
        if(settings_.random_intensity) {
            return KEY_REFUSED;
        }
        if(key == '<') {
            decrease_value_in_range(settings_.intensity, 0, step, key_count==1);
        } else if(key == '>') {
            increase_value_in_range(settings_.intensity, max_main_dac(), step, key_count==1);
        } else {
            InplaceInputMenu::input_value_in_range(settings_.intensity, 0, max_main_dac(),
                this, MIP_INTENSITY, 3);
        }
        return KEY_ACCEPTED;
    case 'a':
    case 'A':
        if(not settings_.random_intensity) {
            return KEY_REFUSED;
        }
        InplaceInputMenu::input_value_in_range(settings_.min_intensity, 0,
            settings_.max_intensity, this, MIP_MIN_INTENSITY, 3);
        return KEY_ACCEPTED;
    case 'b':
    case 'B':
        if(not settings_.random_intensity) {
            return KEY_REFUSED;
        }
        InplaceInputMenu::input_value_in_range(settings_.max_intensity,
            settings_.min_intensity, max_main_dac(), this, MIP_MAX_INTENSITY, 3);
        return KEY_ACCEPTED;
    default:
        return KEY_UNKNOWN;
    }
}

std::vector<int32_t> SingleLEDMenu::get_saved_state()
{
    // Frequency is stored in mHz
    return { int32_t(settings_.pixel_mode), settings_.random_intensity, settings_.intensity,
        settings_.min_intensity, settings_.max_intensity, scale_, trim_,
        poisson_, int32_t(std::lround(frequency_*1000.0)) };
}

bool SingleLEDMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 9 or state[0] < 0 or state[0] > int32_t(PixelMode::SEQUENCE)
            or state[3] > state[4] or state[8] <= 0) {
        return false;
    }
    for(int i=2; i<=6; ++i) {
        if(state[i] < 0 or state[i] > 255) {
            return false;
        }
    }
    settings_.pixel_mode = PixelMode(state[0]);
    settings_.random_intensity = state[1] != 0;
    settings_.intensity = state[2];
    settings_.min_intensity = state[3];
    settings_.max_intensity = state[4];
    scale_ = state[5];
    trim_ = state[6];
    poisson_ = state[7] != 0;
    frequency_ = state[8]*0.001f;
    apply_limits();
    set_setting_values(false);
    return true;
}

int32_t SingleLEDMenu::get_version()
{
    return 0;
}

int32_t SingleLEDMenu::get_supplier_id()
{
    return 0x474E4953; // "SING"
}
