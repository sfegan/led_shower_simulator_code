#include <algorithm>
#include <cmath>
#include <cstdio>

#include <pico/rand.h>

#include "board.hpp"
#include "build_date.hpp"
#include "event_dispatcher.hpp"
#include "event_sequence.hpp"
#include "input_menu.hpp"
#include "menu.hpp"
#include "pixel_keys.hpp"
#include "single_led_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr float MIN_FREQUENCY = 0.1f; // Hz

    std::string format_value(const char* format, double value)
    {
        char buffer[20];
        snprintf(buffer, sizeof(buffer), format, value);
        return buffer;
    }

    // Rate with about four significant figures, in units that suit its size
    std::string format_rate(double rate)
    {
        if(rate < 1000) {
            return format_value("%.1f Hz", rate);
        }
        rate *= 0.001;
        return format_value(rate < 10 ? "%.3f kHz" : (rate < 100 ? "%.2f kHz" : "%.1f kHz"), rate);
    }

    const char* pixel_mode_name(PixelMode mode)
    {
        switch(mode) {
        case PixelMode::RANDOM:   return "random";
        case PixelMode::SEQUENCE: return "sequence";
        default:                  return "fixed";
        }
    }
}

SingleLEDMenu::SingleLEDMenu():
    SimpleItemValueMenu(make_menu_items(), "Single LED events")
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
    const auto& dispatcher = EventDispatcher::instance();
    if(running_) {
        // Once stopped the last values are left on display
        uint32_t num_events = dispatcher.num_events();
        double time = absolute_time_diff_us(start_time_, get_absolute_time())*1e-6;
        menu_items_[MIP_EVENTS].set_value(std::to_string(num_events));
        menu_items_[MIP_RATE].set_value(format_rate(time > 0 ? num_events/time : 0));
        menu_items_[MIP_GAPS].set_value(std::to_string(dispatcher.num_gaps()));
    } else if(menu_items_[MIP_EVENTS].value.empty()) {
        for(auto item : { MIP_EVENTS, MIP_RATE, MIP_GAPS }) {
            menu_items_[item].set_value("-");
        }
    }
    menu_items_[MIP_RUN].set_onoff(running_);
    if(draw) {
        for(auto item : { MIP_EVENTS, MIP_RATE, MIP_GAPS, MIP_RUN }) {
            draw_item_value(item);
        }
    }
}

void SingleLEDMenu::set_setting_values(bool draw)
{
    auto vdist = [this](int main) {
        return format_value("%.3f", board::calculate_vdist(main, scale_, trim_)); };
    menu_items_[MIP_MAX_RATE].set_value(format_rate(max_rate()));
    menu_items_[MIP_VDIST].set_value(settings_.random_intensity ?
        vdist(settings_.min_intensity) + " / " + vdist(settings_.max_intensity) :
        vdist(settings_.intensity));

    menu_items_[MIP_PIXEL_MODE].set_value(pixel_mode_name(settings_.pixel_mode));
    menu_items_[MIP_ROWCOL].set_value(settings_.pixel_mode == PixelMode::FIXED ?
        pixel_name(settings_.row, settings_.col) : "--");
    menu_items_[MIP_INTENSITY_MODE].set_value(settings_.random_intensity ? "random" : "fixed");
    // Do not show the settings that are not used
    bool random = settings_.random_intensity;
    menu_items_[MIP_INTENSITY].set_value(
        random ? "--" : std::to_string(settings_.intensity));
    menu_items_[MIP_MIN_INTENSITY].set_value(
        random ? std::to_string(settings_.min_intensity) : "--");
    menu_items_[MIP_MAX_INTENSITY].set_value(
        random ? std::to_string(settings_.max_intensity) : "--");
    menu_items_[MIP_SCALE].set_value(std::to_string(scale_));
    menu_items_[MIP_TRIM].set_value(std::to_string(trim_));
    menu_items_[MIP_TIMING_MODE].set_value(settings_.poisson ? "Poisson" : "periodic");
    // All digits that can be set with the +/- keys are shown
    menu_items_[MIP_FREQUENCY].set_value(settings_.frequency < 1000 ?
        format_value("%.1f Hz", settings_.frequency) :
        format_value("%.3f kHz", settings_.frequency*0.001));
    if(draw) {
        for(int item = MIP_MAX_RATE; item < MIP_RUN; ++item) {
            if(item != MIP_EMPTY_LINE) {
                draw_item_value(item);
            }
        }
    }
}

uint64_t SingleLEDMenu::min_interval() const
{
    return EventSequenceBuilder(EventPlayer::clock_hz()).min_interval(
        1, settings_.random_intensity, false);
}

double SingleLEDMenu::max_rate() const
{
    return double(EventPlayer::clock_hz())/min_interval();
}

void SingleLEDMenu::apply_limits()
{
    int max_main = board::max_main_dac(scale_, trim_);
    settings_.intensity = std::min(settings_.intensity, max_main);
    settings_.max_intensity = std::min(settings_.max_intensity, max_main);
    settings_.min_intensity = std::min(settings_.min_intensity, settings_.max_intensity);
    settings_.frequency = std::min(settings_.frequency, float(max_rate()));
}

void SingleLEDMenu::change_frequency(bool increase, bool fast)
{
    // Steps are 0.1Hz up to 30Hz, 1Hz up to 300Hz, 10Hz up to 3kHz and so on, or ten
    // times larger if the key is held down. The result is a multiple of the step.
    double frequency = settings_.frequency;
    double step = 0.1;
    while(increase ? frequency >= 299.99*step : frequency > 300.01*step) {
        step *= 10;
    }
    if(fast) {
        step *= 10;
    }
    frequency = (std::floor(frequency/step + 0.5) + (increase ? 1 : -1))*step;
    float new_frequency = std::min(std::max(frequency, double(MIN_FREQUENCY)), max_rate());
    if(new_frequency == settings_.frequency) {
        beep();
    }
    settings_.frequency = new_frequency;
}

void SingleLEDMenu::start()
{
    generator_.configure(settings_, EventPlayer::clock_hz(), min_interval(), get_rand_32());
    EventDispatcher::instance().start(&generator_, scale_, trim_);
    start_time_ = get_absolute_time();
    running_ = true;
}

void SingleLEDMenu::stop()
{
    if(running_) {
        EventDispatcher::instance().stop();
        set_progress_values(false);
        running_ = false;
        board::select_pixel(settings_.row, settings_.col);
    }
}

bool SingleLEDMenu::event_loop_starting(int& return_code)
{
    // Lines may have been left on by the engineering menu
    board::outputs_off();
    auto state = board::read_state();
    settings_.row = state.row;
    settings_.col = state.col;
    apply_limits();
    set_setting_values(false);
    set_progress_values(false);
    return true;
}

void SingleLEDMenu::event_loop_finishing(int& return_code)
{
    stop();
}

bool SingleLEDMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    if(key == 'q' or key == 'Q') {
        return_code = 0;
        return false;
    }

    if(running_) {
        // Settings cannot be changed while events are being generated
        if(key == 'E') {
            stop();
            set_progress_values();
        } else if(key_count == 1) {
            beep();
        }
        return true;
    }

    if(settings_.pixel_mode == PixelMode::FIXED
            and process_pixel_keys(settings_.row, settings_.col, key, key_count))
    {
        board::select_pixel(settings_.row, settings_.col);
        set_setting_values();
        return true;
    }

    // Refuse to change intensity settings that are not used
    static const std::string fixed_keys = "<>mM";
    static const std::string random_keys = "aAbB";
    const std::string& unused_keys = settings_.random_intensity ? fixed_keys : random_keys;
    if(key > 0 and key < 128 and unused_keys.find(char(key)) != std::string::npos) {
        if(key_count == 1) {
            beep();
        }
        return true;
    }

    int max_main = board::max_main_dac(scale_, trim_);
    int step = key_count >= 15 ? 5 : 1;
    switch(key) {
    case 'p':
    case 'P':
        switch(settings_.pixel_mode) {
        case PixelMode::FIXED:    settings_.pixel_mode = PixelMode::RANDOM;   break;
        case PixelMode::RANDOM:   settings_.pixel_mode = PixelMode::SEQUENCE; break;
        case PixelMode::SEQUENCE: settings_.pixel_mode = PixelMode::FIXED;    break;
        }
        break;
    case 'i':
    case 'I':
        settings_.random_intensity = !settings_.random_intensity;
        break;
    case '<':
        decrease_value_in_range(settings_.intensity, 0, step, key_count==1);
        break;
    case '>':
        increase_value_in_range(settings_.intensity, max_main, step, key_count==1);
        break;
    case 'm':
    case 'M':
        InplaceInputMenu::input_value_in_range(settings_.intensity, 0, max_main,
            this, MIP_INTENSITY, 3);
        break;
    case 'a':
    case 'A':
        InplaceInputMenu::input_value_in_range(settings_.min_intensity, 0,
            settings_.max_intensity, this, MIP_MIN_INTENSITY, 3);
        break;
    case 'b':
    case 'B':
        InplaceInputMenu::input_value_in_range(settings_.max_intensity,
            settings_.min_intensity, max_main, this, MIP_MAX_INTENSITY, 3);
        break;
    case 's':
    case 'S':
        InplaceInputMenu::input_value_in_range(scale_, 0, 255, this, MIP_SCALE);
        break;
    case 't':
    case 'T':
        InplaceInputMenu::input_value_in_range(trim_, 0, 255, this, MIP_TRIM);
        break;
    case 'd':
    case 'D':
        settings_.poisson = !settings_.poisson;
        break;
    case '+':
    case '=':
        change_frequency(true, key_count > 10);
        break;
    case '-':
    case '_':
        change_frequency(false, key_count > 10);
        break;
    case 'f':
    case 'F':
        InplaceInputMenu::input_value_in_range(settings_.frequency, MIN_FREQUENCY,
            float(max_rate()), this, MIP_FREQUENCY, 10);
        break;
    case 'E':
        start();
        set_progress_values();
        return true;
    default:
        if(key_count == 1) {
            beep();
        }
        return true;
    }
    apply_limits();
    set_setting_values();
    return true;
}

bool SingleLEDMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    ++heartbeat_timer_count_;
    if(controller_is_connected) {
        if(running_ and heartbeat_timer_count_ % 50 == 0) {
            set_progress_values();
        }
        if(heartbeat_timer_count_ == 100) {
            set_heartbeat(!heartbeat_);
        }
    }
    if(heartbeat_timer_count_ == 100) {
        heartbeat_timer_count_ = 0;
    }
    return true;
}

std::vector<int32_t> SingleLEDMenu::get_saved_state()
{
    // Frequency is stored in mHz
    return { int32_t(settings_.pixel_mode), settings_.random_intensity, settings_.intensity,
        settings_.min_intensity, settings_.max_intensity, scale_, trim_,
        settings_.poisson, int32_t(std::lround(settings_.frequency*1000.0)) };
}

bool SingleLEDMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 9 or state[0] < 0 or state[0] > int32_t(PixelMode::SEQUENCE)
            or state[3] > state[4] or state[8] < 1000*MIN_FREQUENCY) {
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
    settings_.poisson = state[7] != 0;
    settings_.frequency = state[8]*0.001f;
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
