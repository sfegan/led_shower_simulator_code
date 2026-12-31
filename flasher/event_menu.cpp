#include <algorithm>
#include <cmath>
#include <cstdio>

#include <pico/rand.h>

#include "board.hpp"
#include "build_date.hpp"
#include "event_dispatcher.hpp"
#include "event_menu.hpp"
#include "input_menu.hpp"
#include "popup_menu.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

EventMenu::EventMenu(const std::vector<MenuItem>& menu_items, const std::string& title,
        const CommonItems& common_items):
    SimpleItemValueMenu(menu_items, title), common_items_(common_items)
{
    // nothing to see here
}

EventMenu::~EventMenu()
{
    // nothing to see here
}

std::string EventMenu::format_value(const char* format, double value)
{
    char buffer[20];
    snprintf(buffer, sizeof(buffer), format, value);
    return buffer;
}

std::string EventMenu::format_rate(double rate)
{
    // About four significant figures, in units that suit the size
    if(rate < 1000) {
        return format_value("%.1f Hz", rate);
    }
    if(rate >= 1e6) {
        return format_value(rate < 1e7 ? "%.3f MHz" : "%.2f MHz", rate*1e-6);
    }
    rate *= 0.001;
    return format_value(rate < 10 ? "%.3f kHz" : (rate < 100 ? "%.2f kHz" : "%.1f kHz"), rate);
}

std::string EventMenu::frequency() const
{
    // Unlike the other rates show all digits that can be set with the +/- keys
    return frequency_ < 1000 ? format_value("%.1f Hz", frequency_) :
        frequency_ < 1e6f ? format_value("%.3f kHz", frequency_*0.001) :
        format_value("%.3f MHz", frequency_*1e-6);
}

std::string EventMenu::vdist(int main) const
{
    return format_value("%.3f", board::calculate_vdist(main, scale_, trim_));
}

int EventMenu::max_main_dac() const
{
    return board::max_main_dac(scale_, trim_);
}

double EventMenu::max_rate() const
{
    const uint32_t clock_hz = EventPlayer::clock_hz();
    return double(clock_hz)/min_interval(clock_hz);
}

void EventMenu::apply_limits()
{
    limit_settings();
    frequency_ = std::max(std::min(frequency_, float(max_rate())), MIN_FREQUENCY);
}

void EventMenu::change_frequency(bool increase, bool fast)
{
    // Steps are 0.1Hz up to 30Hz, 1Hz up to 300Hz, 10Hz up to 3kHz and so on, or ten
    // times larger if the key is held down. The result is a multiple of the step.
    double frequency = frequency_;
    double step = 0.1;
    while(increase ? frequency >= 299.99*step : frequency > 300.01*step) {
        step *= 10;
    }
    if(fast) {
        step *= 10;
    }
    frequency = (std::floor(frequency/step + 0.5) + (increase ? 1 : -1))*step;
    float new_frequency = std::min(std::max(frequency, double(MIN_FREQUENCY)), max_rate());
    if(new_frequency == frequency_) {
        beep();
    }
    frequency_ = new_frequency;
}

void EventMenu::update_progress()
{
    const auto& dispatcher = EventDispatcher::instance();
    uint32_t num_events = dispatcher.num_events();
    double time = absolute_time_diff_us(start_time_, get_absolute_time())*1e-6;
    // Read after the total, so could be larger by those in one buffer, if still running
    uint32_t num_marked = std::min(dispatcher.num_marked(), num_events);
    num_events_ = std::to_string(num_events);
    num_marked_ = std::to_string(num_marked);
    num_unmarked_ = std::to_string(num_events - num_marked);
    num_gaps_ = std::to_string(dispatcher.num_gaps());
    average_rate_ = format_rate(time > 0 ? num_events/time : 0);
}

void EventMenu::start()
{
    if(const char* reason = reason_not_to_start()) {
        PopupMenu popup(reason, 0, true, this, "Cannot start events");
        popup.event_loop();
        this->redraw();
        return;
    }
    auto state = board::read_state();
    selected_row_ = state.row;
    selected_col_ = state.col;
    const uint32_t clock_hz = EventPlayer::clock_hz();
    start_dispatcher(clock_hz, min_interval(clock_hz), get_rand_32());
    start_time_ = get_absolute_time();
    running_ = true;
    update_progress();
}

void EventMenu::stop()
{
    if(running_) {
        EventDispatcher::instance().stop();
        update_progress();
        running_ = false;
        board::select_pixel(selected_row_, selected_col_);
    }
}

bool EventMenu::event_loop_starting(int& return_code)
{
    // Lines may have been left on by the engineering menu
    board::outputs_off();
    auto state = board::read_state();
    set_first_pixel(state.row, state.col);
    apply_limits();
    set_setting_values(false);
    set_progress_values(false);
    return true;
}

void EventMenu::event_loop_finishing(int& return_code)
{
    stop();
}

bool EventMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    if(key == 'q' or key == 'Q') {
        return_code = 0;
        return false;
    }

    if(key == 'E') {
        if(running_) {
            stop();
        } else {
            start();
        }
        set_progress_values();
        return true;
    }

    if(key == 23 /* ctrl-w */ and not running_) {
        save_state_with_popup(*this, this);
        return true;
    }

    // Settings cannot be changed, or saved, while events are being generated
    KeyResult result = running_ ? KEY_REFUSED : process_setting_key(key, key_count);

    if(result == KEY_UNKNOWN) {
        result = KEY_ACCEPTED;
        switch(key) {
        case 's':
        case 'S':
            InplaceInputMenu::input_value_in_range(scale_, 0, 255, this, common_items_.scale);
            break;
        case 't':
        case 'T':
            InplaceInputMenu::input_value_in_range(trim_, 0, 255, this, common_items_.trim);
            break;
        case 'd':
        case 'D':
            poisson_ = !poisson_;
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
            InplaceInputMenu::input_frequency_in_range(frequency_, MIN_FREQUENCY,
                float(max_rate()), this, common_items_.frequency, 10);
            break;
        default:
            result = KEY_REFUSED;
        }
    }

    if(result == KEY_REFUSED) {
        if(key_count == 1) {
            beep();
        }
        return true;
    }
    apply_limits();
    set_setting_values();
    return true;
}

bool EventMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    if(running_ and num_events_to_do() > 0
            and EventDispatcher::instance().num_events() >= num_events_to_do()) {
        stop(); // Finished
        if(controller_is_connected) {
            set_progress_values();
        }
    }

    ++heartbeat_timer_count_;
    if(controller_is_connected) {
        if(running_ and heartbeat_timer_count_ % 50 == 0) {
            update_progress();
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
