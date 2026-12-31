#include <algorithm>
#include <cmath>
#include <cstdio>

#include "board.hpp"
#include "build_date.hpp"
#include "charge_test_menu.hpp"
#include "event_dispatcher.hpp"
#include "input_menu.hpp"
#include "pixel_keys.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Limits of settings, in the units shown
    constexpr float MIN_SHORT_TIME = 0.05f;     // Charge and trigger, us
    constexpr float MAX_SHORT_TIME = 1000.0f;
    constexpr float MIN_LONG_TIME  = 0.001f;    // Hold and wait, ms
    constexpr float MAX_LONG_TIME  = 100000.0f;
    constexpr float MAX_LOGGER_FREQUENCY = 100000.0f; // Hz
    constexpr int MAX_HOLD_TIMES = 100;
    constexpr int MAX_REPEATS = 9999;

    std::string format_value(const char* format, double value)
    {
        char buffer[20];
        snprintf(buffer, sizeof(buffer), format, value);
        return buffer;
    }
}

ChargeTestMenu::ChargeTestMenu():
    SimpleItemValueMenu(make_menu_items(), "Charge and hold test")
{
    set_setting_values(false);
    set_progress_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> ChargeTestMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_CYCLES)     = {"Number of cycles", 17, "-"};
    menu_items.at(MIP_CYCLE_TIME) = {"Time for each cycle, or left in scan", 14, ""};
    menu_items.at(MIP_HOLD_NOW)   = {"Hold time at present, and reference if used (ms)", 17, "-"};
    menu_items.at(MIP_VDIST)      = {"VDIST calculated from DACs (V)", 6, ""};

    menu_items.at(MIP_ROWCOL)     = {"Cursors : Change column & row", 3, ""};
    menu_items.at(MIP_INTENSITY)  = {"</m/>   : Intensity (MAIN DAC)", 3, ""};
    menu_items.at(MIP_DACS)       = {"s, t    : SCALE and TRIM DACs", 9, ""};
    menu_items.at(MIP_CHARGE)     = {"c       : Time to charge pixel (us)", 10, ""};
    menu_items.at(MIP_HOLD_MODE)  = {"g       : Hold time fixed, scan or interleaved scan", 11, ""};
    menu_items.at(MIP_HOLD)       = {"h       : Hold time, or first and reference (ms)", 10, ""};
    menu_items.at(MIP_LAST_HOLD)  = {"k       : Last hold time of scan (ms)", 10, ""};
    menu_items.at(MIP_SCAN_STEPS) = {"n, r    : Number of times in scan, repeats of each", 10, ""};
    menu_items.at(MIP_LOGGER)     = {"l       : Data logger pulses (GPIO22) in hold (Hz)", 10, ""};
    menu_items.at(MIP_TRIGGER)    = {"x       : Duration of trigger (us)", 10, ""};
    menu_items.at(MIP_WAIT)       = {"o       : Time from trigger to next charge (ms)", 10, ""};
    menu_items.at(MIP_RUN)        = {"E       : Start / stop", 4, ""};
    menu_items.at(MIP_EXIT)       = {"q, Ctrl-w : Stop and exit menu, save settings of this menu to flash", 0, ""};
    return menu_items;
}

void ChargeTestMenu::set_progress_values(bool draw)
{
    if(running_) {
        // Left on display once stopped
        uint32_t num_done = EventDispatcher::instance().num_events();
        uint32_t num_cycles = ChargeTestGenerator::num_cycles(settings_);
        std::string cycles = std::to_string(num_done);
        if(num_cycles > 0) {
            cycles += " / " + std::to_string(num_cycles);
            num_done = std::min(num_done, num_cycles - 1); // When finished show the last
            const double elapsed = absolute_time_diff_us(start_time_, get_absolute_time())*1e-6;
            menu_items_[MIP_CYCLE_TIME].set_value(
                format_value("%.1f s", std::max(scan_time() - elapsed, 0.0)));
        }
        menu_items_[MIP_CYCLES].set_value(cycles);

        auto format_ms = [](double ms) { return format_value(ms < 1000 ? "%.3f" : "%.1f", ms); };
        if(settings_.hold_mode == HoldMode::INTERLEAVED) {
            // Do not alternate between the two. The reference is the first of each pair.
            menu_items_[MIP_HOLD_NOW].set_value(
                format_ms(ChargeTestGenerator::hold_time_ms(settings_, num_done | 1))
                + " / " + format_ms(settings_.hold_time_ms));
        } else {
            menu_items_[MIP_HOLD_NOW].set_value(
                format_ms(ChargeTestGenerator::hold_time_ms(settings_, num_done)));
        }
    }
    menu_items_[MIP_RUN].set_onoff(running_);
    if(draw) {
        draw_item_value(MIP_CYCLES);
        draw_item_value(MIP_CYCLE_TIME);
        draw_item_value(MIP_HOLD_NOW);
        draw_item_value(MIP_RUN);
    }
}

void ChargeTestMenu::set_setting_values(bool draw)
{
    const bool scan = settings_.hold_mode != HoldMode::FIXED;
    menu_items_[MIP_CYCLE_TIME].set_value(scan ? format_value("%.1f s", scan_time()) :
        format_value("%.3f ms", other_time_ms() + settings_.hold_time_ms));
    menu_items_[MIP_VDIST].set_value(format_value("%.3f",
        board::calculate_vdist(settings_.intensity, scale_, trim_)));
    menu_items_[MIP_ROWCOL].set_value(pixel_name(settings_.row, settings_.col));
    menu_items_[MIP_INTENSITY].set_value(std::to_string(settings_.intensity));
    menu_items_[MIP_DACS].set_value(std::to_string(scale_) + " / " + std::to_string(trim_));
    menu_items_[MIP_CHARGE].set_value(format_value("%.3f", settings_.charge_time_us));
    menu_items_[MIP_HOLD_MODE].set_value(!scan ? "fixed" :
        settings_.hold_mode == HoldMode::SCAN ? "scan" : "interleaved");
    menu_items_[MIP_HOLD].set_value(format_value("%.3f", settings_.hold_time_ms));
    menu_items_[MIP_LAST_HOLD].set_value(
        scan ? format_value("%.3f", settings_.last_hold_time_ms) : "--");
    menu_items_[MIP_SCAN_STEPS].set_value(scan ? std::to_string(settings_.num_hold_times)
        + " / " + std::to_string(settings_.num_repeats) : "--");
    menu_items_[MIP_LOGGER].set_value(settings_.logger_frequency > 0 ?
        format_value("%.1f", settings_.logger_frequency) : "off");
    menu_items_[MIP_TRIGGER].set_value(format_value("%.3f", settings_.trigger_time_us));
    menu_items_[MIP_WAIT].set_value(format_value("%.3f", settings_.wait_time_ms));
    if(draw) {
        for(int item = MIP_CYCLE_TIME; item < MIP_RUN; ++item) {
            if(item != MIP_EMPTY_LINE) {
                draw_item_value(item);
            }
        }
    }
}

double ChargeTestMenu::other_time_ms() const
{
    return settings_.wait_time_ms
        + 0.001*(double(settings_.charge_time_us) + settings_.trigger_time_us);
}

double ChargeTestMenu::scan_time() const
{
    // The last two cycles of each step are the reference, if used, and the step itself
    const bool interleaved = settings_.hold_mode == HoldMode::INTERLEAVED;
    const int num_per_step = ChargeTestGenerator::num_cycles(settings_)/settings_.num_hold_times;
    double total_ms = 0;
    for(int i=0; i<settings_.num_hold_times; ++i) {
        const uint32_t last = (i+1)*num_per_step - 1;
        const double hold = ChargeTestGenerator::hold_time_ms(settings_, last);
        const double other_hold = interleaved ? double(settings_.hold_time_ms) : hold;
        total_ms += num_per_step*(other_time_ms() + 0.5*(hold + other_hold));
    }
    return total_ms*0.001;
}

void ChargeTestMenu::start()
{
    generator_.configure(settings_);
    EventDispatcher::instance().start(&generator_, scale_, trim_);
    start_time_ = get_absolute_time();
    running_ = true;
}

void ChargeTestMenu::stop()
{
    if(running_) {
        EventDispatcher::instance().stop();
        set_progress_values(false);
        running_ = false;
        set_setting_values(false); // Show time for whole scan again
        board::select_pixel(settings_.row, settings_.col);
    }
}

bool ChargeTestMenu::event_loop_starting(int& return_code)
{
    // Lines may have been left on by the engineering menu
    board::outputs_off();
    auto state = board::read_state();
    settings_.row = state.row;
    settings_.col = state.col;
    settings_.intensity = std::min(settings_.intensity, board::max_main_dac(scale_, trim_));
    set_setting_values(false);
    set_progress_values(false);
    return true;
}

void ChargeTestMenu::event_loop_finishing(int& return_code)
{
    stop();
}

bool ChargeTestMenu::process_key_press(int key, int key_count, int& return_code,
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

    if(running_) {
        // Settings cannot be changed while running
        if(key_count == 1) {
            beep();
        }
        return true;
    }

    if(key == 23 /* ctrl-w */) {
        save_state_with_popup(*this, this);
        return true;
    }

    if(process_pixel_keys(settings_.row, settings_.col, key, key_count)) {
        board::select_pixel(settings_.row, settings_.col);
        set_setting_values();
        return true;
    }

    // Refuse to change settings that are not used
    static const std::string scan_keys = "kKnNrR";
    if(settings_.hold_mode == HoldMode::FIXED and key > 0 and key < 128
            and scan_keys.find(char(key)) != std::string::npos) {
        if(key_count == 1) {
            beep();
        }
        return true;
    }

    const int max_main = board::max_main_dac(scale_, trim_);
    const int step = key_count >= 15 ? 5 : 1;
    auto input = [this](float& value, float min, float max, int iitem) {
        InplaceInputMenu::input_value_in_range(value, min, max, this, iitem, 10); };
    switch(key) {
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
    case 's':
    case 'S':
        InplaceInputMenu::input_value_in_range(scale_, 0, 255, this, MIP_DACS);
        break;
    case 't':
    case 'T':
        InplaceInputMenu::input_value_in_range(trim_, 0, 255, this, MIP_DACS);
        break;
    case 'c':
    case 'C':
        input(settings_.charge_time_us, MIN_SHORT_TIME, MAX_SHORT_TIME, MIP_CHARGE);
        break;
    case 'h':
    case 'H':
        input(settings_.hold_time_ms, MIN_LONG_TIME, MAX_LONG_TIME, MIP_HOLD);
        break;
    case 'g':
    case 'G':
        switch(settings_.hold_mode) {
        case HoldMode::FIXED: settings_.hold_mode = HoldMode::SCAN;        break;
        case HoldMode::SCAN:  settings_.hold_mode = HoldMode::INTERLEAVED; break;
        default:              settings_.hold_mode = HoldMode::FIXED;       break;
        }
        break;
    case 'k':
    case 'K':
        input(settings_.last_hold_time_ms, MIN_LONG_TIME, MAX_LONG_TIME, MIP_LAST_HOLD);
        break;
    case 'n':
    case 'N':
        InplaceInputMenu::input_value_in_range(settings_.num_hold_times, 2, MAX_HOLD_TIMES,
            this, MIP_SCAN_STEPS, 3);
        break;
    case 'r':
    case 'R':
        InplaceInputMenu::input_value_in_range(settings_.num_repeats, 1, MAX_REPEATS,
            this, MIP_SCAN_STEPS, 4);
        break;
    case 'l':
    case 'L':
        InplaceInputMenu::input_frequency_in_range(settings_.logger_frequency, 0,
            MAX_LOGGER_FREQUENCY, this, MIP_LOGGER, 10);
        break;
    case 'x':
    case 'X':
        input(settings_.trigger_time_us, MIN_SHORT_TIME, MAX_SHORT_TIME, MIP_TRIGGER);
        break;
    case 'o':
    case 'O':
        input(settings_.wait_time_ms, MIN_LONG_TIME, MAX_LONG_TIME, MIP_WAIT);
        break;
    default:
        if(key_count == 1) {
            beep();
        }
        return true;
    }
    settings_.intensity = std::min(settings_.intensity, board::max_main_dac(scale_, trim_));
    set_setting_values();
    return true;
}

bool ChargeTestMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    const uint32_t num_cycles = ChargeTestGenerator::num_cycles(settings_);
    if(running_ and num_cycles > 0 and EventDispatcher::instance().num_events() >= num_cycles) {
        stop(); // Scan is finished
        if(controller_is_connected) {
            set_progress_values();
        }
    }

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

std::vector<int32_t> ChargeTestMenu::get_saved_state()
{
    // All times and frequencies are multiplied by 1000
    auto scaled = [](float value) { return int32_t(std::lround(value*1000.0)); };
    return { settings_.intensity, scale_, trim_, scaled(settings_.charge_time_us),
        scaled(settings_.hold_time_ms), scaled(settings_.trigger_time_us),
        scaled(settings_.wait_time_ms), scaled(settings_.logger_frequency),
        int32_t(settings_.hold_mode), scaled(settings_.last_hold_time_ms),
        settings_.num_hold_times, settings_.num_repeats };
}

bool ChargeTestMenu::set_saved_state(const std::vector<int32_t>& state)
{
    // At first there was no scan
    const bool has_scan = state.size() == 12;
    if(state.size() != 8 and not has_scan) {
        return false;
    }
    for(int i=0; i<3; ++i) {
        if(state[i] < 0 or state[i] > 255) {
            return false;
        }
    }
    ChargeTestSettings settings;
    settings.intensity = state[0];
    settings.charge_time_us = state[3]*0.001f;
    settings.hold_time_ms = state[4]*0.001f;
    settings.trigger_time_us = state[5]*0.001f;
    settings.wait_time_ms = state[6]*0.001f;
    settings.logger_frequency = state[7]*0.001f;
    auto is_valid = [](float value, float min, float max) {
        return value >= 0.999f*min and value <= 1.001f*max; };
    if(not is_valid(settings.charge_time_us, MIN_SHORT_TIME, MAX_SHORT_TIME)
            or not is_valid(settings.hold_time_ms, MIN_LONG_TIME, MAX_LONG_TIME)
            or not is_valid(settings.trigger_time_us, MIN_SHORT_TIME, MAX_SHORT_TIME)
            or not is_valid(settings.wait_time_ms, MIN_LONG_TIME, MAX_LONG_TIME)
            or not is_valid(settings.logger_frequency, 0, MAX_LOGGER_FREQUENCY)) {
        return false;
    }
    if(has_scan) {
        settings.hold_mode = HoldMode(state[8]);
        settings.last_hold_time_ms = state[9]*0.001f;
        settings.num_hold_times = state[10];
        settings.num_repeats = state[11];
        if(state[8] < 0 or state[8] > int32_t(HoldMode::INTERLEAVED)
                or not is_valid(settings.last_hold_time_ms, MIN_LONG_TIME, MAX_LONG_TIME)
                or state[10] < 2 or state[10] > MAX_HOLD_TIMES
                or state[11] < 1 or state[11] > MAX_REPEATS) {
            return false;
        }
    }
    settings_ = settings;
    scale_ = state[1];
    trim_ = state[2];
    set_setting_values(false);
    return true;
}

int32_t ChargeTestMenu::get_version()
{
    return 0;
}

int32_t ChargeTestMenu::get_supplier_id()
{
    return 0x54474843; // "CHGT"
}
