#include <algorithm>
#include <cmath>

#include "board.hpp"
#include "build_date.hpp"
#include "event_dispatcher.hpp"
#include "event_sequence.hpp"
#include "input_menu.hpp"
#include "pixel_keys.hpp"
#include "two_led_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr float DELAY_STEP_NS = 0.25f;

    bool is_same_pixel(const board::Pixel& a, const board::Pixel& b)
    {
        return a.row == b.row and a.col == b.col;
    }
}

TwoLEDMenu::TwoLEDMenu():
    EventMenu(make_menu_items(), "Two LED events", { MIP_DACS, MIP_DACS, MIP_FREQUENCY })
{
    limit_settings(); // Makes the pixels different
    set_setting_values(false);
    set_progress_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> TwoLEDMenu::make_menu_items()
{
    // Values given for each LED are shown as "LED 1 / LED 2", with the one being
    // changed in reverse video. These are wide, so for the menu to fit in 80 columns
    // the descriptions must be no longer than 45 characters.
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_EVENTS)          = {"Events, and gaps when not ready in time", 16, ""};
    menu_items.at(MIP_RATE)            = {"Average rate since start", 11, ""};
    menu_items.at(MIP_MAX_RATE)        = {"Maximum rate of board with these settings", 11, ""};
    menu_items.at(MIP_VDIST)           = {"VDIST of LEDs, or range if random (V)", 22, ""};

    menu_items.at(MIP_LED)             = {"/          : Switch LED being changed", 5, ""};
    menu_items.at(MIP_PIXEL)           = {"p, cursors : Pixel, fixed, RND, SEQ or NBR", 9, ""};
    menu_items.at(MIP_INTENSITY)       = {"i, </m/>   : Intensity, fixed, RND or SAME", 10, ""};
    menu_items.at(MIP_INTENSITY_RANGE) = {"a, b       : Minimum and maximum if RND", 7, ""};
    menu_items.at(MIP_DACS)            = {"s, t       : SCALE and TRIM DACs", 9, ""};
    menu_items.at(MIP_DELAY)           = {"y, l       : Delay of LED 2 (ns), or RND", 6, ""};
    menu_items.at(MIP_DELAY_RANGE)     = {"j, k       : Minimum and maximum if RND (ns)", 11, ""};
    menu_items.at(MIP_TIMING_MODE)     = {"d          : Periodic or Poisson events", 8, ""};
    menu_items.at(MIP_FREQUENCY)       = {"-/f/+      : Average frequency, e.g. 20k, 2M", 11, ""};
    menu_items.at(MIP_RUN)             = {"E          : Start / stop events", 4, ""};
    menu_items.at(MIP_SAVE)            = {"Ctrl-w     : Save settings of this menu to flash", 0, ""};
    menu_items.at(MIP_EXIT)            = {"q          : Stop events and exit menu", 0, ""};
    return menu_items;
}

void TwoLEDMenu::set_progress_values(bool draw)
{
    menu_items_[MIP_EVENTS].set_value(num_events_ + " / " + num_gaps_);
    menu_items_[MIP_RATE].set_value(average_rate_);
    menu_items_[MIP_RUN].set_onoff(running_);
    if(draw) {
        for(auto item : { MIP_EVENTS, MIP_RATE, MIP_RUN }) {
            draw_item_value(item);
        }
    }
}

std::string TwoLEDMenu::led_pixel_name(int iled) const
{
    const auto& led = settings_.leds[iled];
    return led.pixel_mode == PixelMode::FIXED ?
        pixel_name(led.pixel.row, led.pixel.col) : short_name(led.pixel_mode);
}

std::string TwoLEDMenu::led_intensity_name(int iled) const
{
    const auto& led = settings_.leds[iled];
    return led.intensity_mode == IntensityMode::FIXED ?
        std::to_string(led.intensity) : short_name(led.intensity_mode);
}

std::string TwoLEDMenu::led_vdist(int iled) const
{
    const auto& led = settings_.leds[iled];
    switch(led.intensity_mode) {
    case IntensityMode::FIXED:  return vdist(led.intensity);
    case IntensityMode::RANDOM:
        return vdist(settings_.min_intensity) + "-" + vdist(settings_.max_intensity);
    default:                    return led_vdist(0); // Same as first
    }
}

void TwoLEDMenu::set_pair_value(int iitem, const std::string& a, const std::string& b)
{
    const std::string value = a + " / " + b;
    if(iled_ == 0) {
        menu_items_[iitem].set_value_highlight(value, 0, a.size());
    } else {
        menu_items_[iitem].set_value_highlight(value, a.size() + 3, value.size());
    }
}

void TwoLEDMenu::set_setting_values(bool draw)
{
    // Settings that are not used are not shown
    auto ns = [](int delay) { return format_value("%.2f", delay*DELAY_STEP_NS); };

    menu_items_[MIP_MAX_RATE].set_value(format_rate(max_rate()));
    if(led_vdist(0) == led_vdist(1)) {
        menu_items_[MIP_VDIST].set_value(led_vdist(0));
    } else {
        set_pair_value(MIP_VDIST, led_vdist(0), led_vdist(1));
    }
    menu_items_[MIP_LED].set_value(iled_ == 0 ? "LED 1" : "LED 2");
    set_pair_value(MIP_PIXEL, led_pixel_name(0), led_pixel_name(1));
    set_pair_value(MIP_INTENSITY, led_intensity_name(0), led_intensity_name(1));
    const bool any_random = settings_.leds[0].intensity_mode == IntensityMode::RANDOM
        or settings_.leds[1].intensity_mode == IntensityMode::RANDOM;
    menu_items_[MIP_INTENSITY_RANGE].set_value(any_random ? std::to_string(settings_.min_intensity)
        + "-" + std::to_string(settings_.max_intensity) : "--");
    menu_items_[MIP_DACS].set_value(std::to_string(scale_) + " / " + std::to_string(trim_));
    menu_items_[MIP_DELAY].set_value(
        settings_.random_delay ? "RND" : ns(settings_.delay));
    menu_items_[MIP_DELAY_RANGE].set_value(settings_.random_delay ?
        ns(settings_.min_delay) + "-" + ns(settings_.max_delay) : "--");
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

void TwoLEDMenu::set_first_pixel(int row, int col)
{
    settings_.leds[0].pixel = { row, col };
}

void TwoLEDMenu::limit_settings()
{
    int max_main = max_main_dac();
    for(auto& led : settings_.leds) {
        led.intensity = std::min(led.intensity, max_main);
    }
    settings_.max_intensity = std::min(settings_.max_intensity, max_main);
    settings_.min_intensity = std::min(settings_.min_intensity, settings_.max_intensity);

    // The second pixel must be fitted, and different to the first if both are fixed. If
    // not then use the one following the first.
    const bool both_fixed = settings_.leds[0].pixel_mode == PixelMode::FIXED
        and settings_.leds[1].pixel_mode == PixelMode::FIXED;
    const auto& first = settings_.leds[0].pixel;
    auto& second = settings_.leds[1].pixel;
    if((both_fixed and is_same_pixel(first, second))
            or not board::is_pixel_fitted(second.row, second.col)) {
        const auto& pixels = board::fitted_pixels();
        for(unsigned i=0; i<pixels.size(); ++i) {
            if(is_same_pixel(pixels[i], first)) {
                second = pixels[(i+1) % pixels.size()];
                break;
            }
        }
    }
}

uint64_t TwoLEDMenu::min_interval(uint32_t clock_hz) const
{
    return EventSequenceBuilder(clock_hz).min_interval(TwoLEDGenerator::event_cost(settings_));
}

const char* TwoLEDMenu::reason_not_to_start() const
{
    if(settings_.leds[0].pixel_mode == PixelMode::FIXED
            and settings_.leds[1].pixel_mode == PixelMode::NEIGHBOR
            and TwoLEDGenerator::find_neighbors(settings_.leds[0].pixel).empty()) {
        return "The pixel of LED 1 has no neighbors on this board";
    }
    return nullptr;
}

void TwoLEDMenu::start_dispatcher(uint32_t clock_hz, uint64_t min_interval, uint32_t seed)
{
    generator_.configure(settings_, seed);
    generator_.intervals().configure(poisson_, frequency_, clock_hz, min_interval);
    EventDispatcher::instance().start(&generator_, scale_, trim_);
}

bool TwoLEDMenu::process_cursor_keys(int key, int key_count)
{
    // If both pixels are fixed then pass over that of the other LED, or stay where we
    // are if there is nothing beyond it
    const auto& other = settings_.leds[1 - iled_];
    board::Pixel pixel = led().pixel;
    if(not process_pixel_keys(pixel.row, pixel.col, key, key_count)) {
        return false;
    }
    if(other.pixel_mode == PixelMode::FIXED and is_same_pixel(pixel, other.pixel)) {
        process_pixel_keys(pixel.row, pixel.col, key, 0);
        if(is_same_pixel(pixel, other.pixel)) {
            if(key_count == 1) {
                beep();
            }
            return true;
        }
    }
    led().pixel = pixel;
    if(iled_ == 0) {
        board::select_pixel(pixel.row, pixel.col);
    }
    return true;
}

void TwoLEDMenu::change_delay(int& delay, int min, int max, int iitem)
{
    float ns = delay*DELAY_STEP_NS;
    if(InplaceInputMenu::input_value_in_range(ns, min*DELAY_STEP_NS, max*DELAY_STEP_NS,
            this, iitem, 6)) {
        delay = std::lround(ns/DELAY_STEP_NS);
    }
}

EventMenu::KeyResult TwoLEDMenu::process_setting_key(int key, int key_count)
{
    if(led().pixel_mode == PixelMode::FIXED and process_cursor_keys(key, key_count)) {
        return KEY_ACCEPTED;
    }

    const bool fixed_intensity = led().intensity_mode == IntensityMode::FIXED;
    const bool random_intensity = led().intensity_mode == IntensityMode::RANDOM
        or settings_.leds[1 - iled_].intensity_mode == IntensityMode::RANDOM;
    const int step = key_count >= 15 ? 5 : 1;
    switch(key) {
    case '/':
        iled_ = 1 - iled_;
        return KEY_ACCEPTED;
    case 'p':
    case 'P':
        switch(led().pixel_mode) {
        case PixelMode::FIXED:  led().pixel_mode = PixelMode::RANDOM;   break;
        case PixelMode::RANDOM: led().pixel_mode = PixelMode::SEQUENCE; break;
        case PixelMode::SEQUENCE:
            led().pixel_mode = (iled_ == 1) ? PixelMode::NEIGHBOR : PixelMode::FIXED;
            break;
        default:                led().pixel_mode = PixelMode::FIXED;    break;
        }
        return KEY_ACCEPTED;
    case 'i':
    case 'I':
        switch(led().intensity_mode) {
        case IntensityMode::FIXED:
            led().intensity_mode = IntensityMode::RANDOM;
            break;
        case IntensityMode::RANDOM:
            led().intensity_mode = (iled_ == 1) ? IntensityMode::SAME : IntensityMode::FIXED;
            break;
        default:
            led().intensity_mode = IntensityMode::FIXED;
            break;
        }
        return KEY_ACCEPTED;
    case '<':
    case '>':
    case 'm':
    case 'M':
        if(not fixed_intensity) {
            return KEY_REFUSED;
        }
        if(key == '<') {
            decrease_value_in_range(led().intensity, 0, step, key_count==1);
        } else if(key == '>') {
            increase_value_in_range(led().intensity, max_main_dac(), step, key_count==1);
        } else {
            // Typed in place of the intensity of this LED
            const int offset = iled_ == 0 ? 0 : led_intensity_name(0).size() + 3;
            InplaceInputMenu::input_value_in_range(led().intensity, 0, max_main_dac(),
                this, MIP_INTENSITY, 3, offset, /* clear_value= */ false);
        }
        return KEY_ACCEPTED;
    case 'a':
    case 'A':
        if(not random_intensity) {
            return KEY_REFUSED;
        }
        InplaceInputMenu::input_value_in_range(settings_.min_intensity, 0, settings_.max_intensity,
            this, MIP_INTENSITY_RANGE, 3);
        return KEY_ACCEPTED;
    case 'b':
    case 'B':
        if(not random_intensity) {
            return KEY_REFUSED;
        }
        InplaceInputMenu::input_value_in_range(settings_.max_intensity, settings_.min_intensity,
            max_main_dac(), this, MIP_INTENSITY_RANGE, 3);
        return KEY_ACCEPTED;
    case 'y':
    case 'Y':
        settings_.random_delay = not settings_.random_delay;
        return KEY_ACCEPTED;
    case 'l':
    case 'L':
        if(settings_.random_delay) {
            return KEY_REFUSED;
        }
        change_delay(settings_.delay, 0, 255, MIP_DELAY);
        return KEY_ACCEPTED;
    case 'j':
    case 'J':
        if(not settings_.random_delay) {
            return KEY_REFUSED;
        }
        change_delay(settings_.min_delay, 0, settings_.max_delay, MIP_DELAY_RANGE);
        return KEY_ACCEPTED;
    case 'k':
    case 'K':
        if(not settings_.random_delay) {
            return KEY_REFUSED;
        }
        change_delay(settings_.max_delay, settings_.min_delay, 255, MIP_DELAY_RANGE);
        return KEY_ACCEPTED;
    default:
        return KEY_UNKNOWN;
    }
}

std::vector<int32_t> TwoLEDMenu::get_saved_state()
{
    // Frequency is stored in mHz
    std::vector<int32_t> state;
    for(const auto& led : settings_.leds) {
        state.insert(state.end(), { int32_t(led.pixel_mode), int32_t(led.intensity_mode),
            led.intensity });
    }
    state.insert(state.end(), { settings_.min_intensity, settings_.max_intensity,
        settings_.random_delay, settings_.delay, settings_.min_delay, settings_.max_delay,
        scale_, trim_, poisson_, int32_t(std::lround(frequency_*1000.0)) });
    return state;
}

bool TwoLEDMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 16 or state[15] <= 0
        or state[0] > int32_t(PixelMode::SEQUENCE) or state[1] > int32_t(IntensityMode::RANDOM)
        or state[3] > int32_t(PixelMode::NEIGHBOR) or state[4] > int32_t(IntensityMode::SAME)
        or state[6] > state[7] or state[10] > state[11]) {
        return false;
    }
    for(int i=0; i<15; ++i) {
        if(state[i] < 0 or state[i] > 255) {
            return false;
        }
    }
    for(int iled=0; iled<2; ++iled) {
        auto& led = settings_.leds[iled];
        const int32_t* values = &state[3*iled];
        led.pixel_mode = PixelMode(values[0]);
        led.intensity_mode = IntensityMode(values[1]);
        led.intensity = values[2];
    }
    settings_.min_intensity = state[6];
    settings_.max_intensity = state[7];
    settings_.random_delay = state[8] != 0;
    settings_.delay = state[9];
    settings_.min_delay = state[10];
    settings_.max_delay = state[11];
    scale_ = state[12];
    trim_ = state[13];
    poisson_ = state[14] != 0;
    frequency_ = state[15]*0.001f;
    apply_limits();
    set_setting_values(false);
    return true;
}

int32_t TwoLEDMenu::get_version()
{
    return 1; // 1: one range of random intensities for both LEDs
}

int32_t TwoLEDMenu::get_supplier_id()
{
    return 0x324F5754; // "TWO2"
}
