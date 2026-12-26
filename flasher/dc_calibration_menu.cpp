#include <algorithm>
#include <cmath>
#include <cstdio>

#include "board.hpp"
#include "build_date.hpp"
#include "menu.hpp"
#include "input_menu.hpp"
#include "popup_menu.hpp"
#include "dc_calibration_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // DAC values for the flash that marks the start of each step: VDIST = 8.0V
    constexpr int FLASH_MAIN  = 206;
    constexpr int FLASH_SCALE = 255;
    constexpr int FLASH_TRIM  = 0;

    constexpr float MIN_TIME = 0.05f; // Seconds
    constexpr float MAX_TIME = 1000.0f;

    constexpr float LOGGER_PULSE_TIME = 0.01f;

    std::string format_value(const char* format, double value)
    {
        char buffer[20];
        snprintf(buffer, sizeof(buffer), format, value);
        return buffer;
    }

    float seconds_since(absolute_time_t start)
    {
        return absolute_time_diff_us(start, get_absolute_time())*1e-6f;
    }

    int32_t to_ms(float seconds)
    {
        return std::lround(seconds*1000);
    }
}

DCCalibrationMenu::DCCalibrationMenu() :
    SimpleItemValueMenu(make_menu_items(), "DC star mode calibration")
{
    set_setting_values(false);
    set_progress_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> DCCalibrationMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_PHASE)     = {"Light", 4, ""};
    menu_items.at(MIP_MAIN)      = {"MAIN DAC, and last value of scan", 9, ""};
    menu_items.at(MIP_VDIST)     = {"VDIST calculated from DACs (V)", 6, ""};
    menu_items.at(MIP_TIME_LEFT) = {"Time to complete scan (s)", 6, ""};
    menu_items.at(MIP_VMIN)      = {"Vmin  : VDIST at first step (V)", 6, ""};
    menu_items.at(MIP_VMAX)      = {"Vmax  : VDIST at last step (V)", 6, ""};
    menu_items.at(MIP_VSTEP)     = {"Vstep : Change in VDIST at each step (V)", 6, ""};

    menu_items.at(MIP_ROWCOL)    = {"Cursors : Change column & row", 3, ""};
    menu_items.at(MIP_SCALE)     = {"s       : SCALE DAC (VREF)", 3, ""};
    menu_items.at(MIP_TRIM)      = {"t       : TRIM DAC (VTRIM)", 3, ""};
    menu_items.at(MIP_INCREMENT) = {"n       : Increment of MAIN DAC at each step", 3, ""};
    menu_items.at(MIP_ON_TIME)   = {"h       : Time with light on at each step (s)", 6, ""};
    menu_items.at(MIP_OFF_TIME)  = {"o       : Time with light off before each step (s)", 6, ""};
    menu_items.at(MIP_LOGGER)    = {"l       : Pulse data logger (GPIO22) at each step", 4, ""};
    menu_items.at(MIP_LOGGER_DELAY) = {"w       : Delay from light on to logger pulse (s)", 6, ""};
    menu_items.at(MIP_FLASH)     = {"f       : Flash LED at start of each step", 4, ""};
    menu_items.at(MIP_SCAN)      = {"E       : Start / stop scan", 4, ""};
    menu_items.at(MIP_EXIT)      = {"q       : Stop scan and exit menu", 0, ""};
    return menu_items;
}

int DCCalibrationMenu::last_main() const
{
    int main = (255/increment_)*increment_;
    while(main > 0 and board::calculate_vdist(main, scale_, trim_) > board::MAX_LINEAR_VDIST) {
        main -= increment_;
    }
    return main;
}

void DCCalibrationMenu::set_progress_values(bool draw)
{
    int last = last_main();
    float step_time = on_time_ + off_time_;
    float time_left = ((last - main_)/increment_ + 1)*step_time;
    if(phase_ == PHASE_OFF) {
        time_left -= seconds_since(phase_start_);
    } else if(phase_ == PHASE_ON) {
        time_left -= off_time_ + seconds_since(phase_start_);
    }

    menu_items_[MIP_PHASE].set_onoff(phase_ == PHASE_ON);
    menu_items_[MIP_MAIN].set_value(std::to_string(main_) + " / " + std::to_string(last));
    menu_items_[MIP_VDIST].set_value(
        format_value("%.3f", board::calculate_vdist(main_, scale_, trim_)));
    menu_items_[MIP_TIME_LEFT].set_value(format_value("%.0f", std::max(time_left, 0.0f)));
    menu_items_[MIP_SCAN].set_onoff(phase_ != PHASE_IDLE);
    if(draw) {
        for(auto item : { MIP_PHASE, MIP_MAIN, MIP_VDIST, MIP_TIME_LEFT, MIP_SCAN }) {
            draw_item_value(item);
        }
    }
}

void DCCalibrationMenu::set_setting_values(bool draw)
{
    menu_items_[MIP_VMIN].set_value(
        format_value("%.3f", board::calculate_vdist(0, scale_, trim_)));
    menu_items_[MIP_VMAX].set_value(
        format_value("%.3f", board::calculate_vdist(last_main(), scale_, trim_)));
    menu_items_[MIP_VSTEP].set_value(
        format_value("%.4f", increment_*board::main_dac_step(scale_)));
    rc_to_value_string(menu_items_[MIP_ROWCOL].value, row_, col_);
    menu_items_[MIP_SCALE].set_value(std::to_string(scale_));
    menu_items_[MIP_TRIM].set_value(std::to_string(trim_));
    menu_items_[MIP_INCREMENT].set_value(std::to_string(increment_));
    menu_items_[MIP_ON_TIME].set_value(format_value("%.2f", on_time_));
    menu_items_[MIP_OFF_TIME].set_value(format_value("%.2f", off_time_));
    menu_items_[MIP_LOGGER].set_onoff(logger_);
    menu_items_[MIP_LOGGER_DELAY].set_value(format_value("%.2f", logger_delay_));
    menu_items_[MIP_FLASH].set_onoff(flash_);
    if(draw) {
        for(auto item : { MIP_VMIN, MIP_VMAX, MIP_VSTEP, MIP_ROWCOL, MIP_SCALE, MIP_TRIM, MIP_INCREMENT, MIP_ON_TIME,
                MIP_OFF_TIME, MIP_LOGGER, MIP_LOGGER_DELAY, MIP_FLASH }) {
            draw_item_value(item);
        }
    }
}

void DCCalibrationMenu::start_scan()
{
    board::outputs_off();
    board::select_pixel(row_, col_);
    if(logger_) {
        board::enable_logger_output(true);
    }
    main_ = 0;
    phase_ = PHASE_OFF;
    phase_start_ = get_absolute_time();
}

void DCCalibrationMenu::stop_scan()
{
    board::stop_dc();
    board::write_dac(board::DAC::MAIN, 0);
    board::enable_logger_output(false);
    logger_high_ = false;
    main_ = 0;
    phase_ = PHASE_IDLE;
}

void DCCalibrationMenu::start_step()
{
    if(flash_) {
        // Charge the pixel now. It flashes when the trigger is raised to turn
        // on DC mode, by which time the DACs are at the values for this step.
        board::write_all_dacs(FLASH_MAIN, FLASH_SCALE, FLASH_TRIM);
        board::charge_pixel();
    }
    board::write_all_dacs(main_, scale_, trim_);
    board::start_dc();
    logger_sent_ = false;
    phase_ = PHASE_ON;
    phase_start_ = get_absolute_time();
}

void DCCalibrationMenu::finish_step()
{
    board::stop_dc();
    if(main_ >= last_main()) {
        stop_scan();
        return;
    }
    main_ += increment_;
    phase_ = PHASE_OFF;
    phase_start_ = get_absolute_time();
}

void DCCalibrationMenu::update_scan()
{
    if(phase_ == PHASE_OFF) {
        if(seconds_since(phase_start_) >= off_time_) {
            start_step();
        }
    } else if(phase_ == PHASE_ON) {
        if(logger_high_ and seconds_since(logger_start_) >= LOGGER_PULSE_TIME) {
            board::set_logger_output(false);
            logger_high_ = false;
        }
        if(logger_ and not logger_sent_ and seconds_since(phase_start_) >= logger_delay_) {
            board::set_logger_output(true);
            logger_start_ = get_absolute_time();
            logger_high_ = true;
            logger_sent_ = true;
        }
        if(seconds_since(phase_start_) >= on_time_ and not logger_high_) {
            finish_step();
        }
    }
}

bool DCCalibrationMenu::event_loop_starting(int& return_code)
{
    // Lines may have been left on by the engineering menu
    board::outputs_off();
    auto state = board::read_state();
    row_ = state.row;
    col_ = state.col;
    set_setting_values(false);
    set_progress_values(false);
    return true;
}

void DCCalibrationMenu::event_loop_finishing(int& return_code)
{
    stop_scan();
}

void DCCalibrationMenu::change_float_setting(float& setting, float min, float max, int iitem)
{
    InplaceInputMenu::input_value_in_range(setting, min, max, this, iitem, 6);
}

bool DCCalibrationMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    if(key == 'q' or key == 'Q') {
        return_code = 0;
        return false;
    }

    if(phase_ != PHASE_IDLE) {
        // Settings cannot be changed during a scan
        if(key == 'E') {
            stop_scan();
            set_progress_values();
        } else if(key_count == 1) {
            beep();
        }
        return true;
    }

    if(process_rc_keys(row_, col_, key, key_count)) {
        board::select_pixel(row_, col_);
        set_setting_values();
        return true;
    }

    switch(key) {
    case 's':
    case 'S':
        InplaceInputMenu::input_value_in_range(scale_, 0, 255, this, MIP_SCALE);
        break;
    case 't':
    case 'T':
        InplaceInputMenu::input_value_in_range(trim_, 0, 255, this, MIP_TRIM);
        break;
    case 'n':
    case 'N':
        InplaceInputMenu::input_value_in_range(increment_, 1, 255, this, MIP_INCREMENT);
        break;
    case 'h':
    case 'H':
        change_float_setting(on_time_, MIN_TIME, MAX_TIME, MIP_ON_TIME);
        break;
    case 'o':
    case 'O':
        change_float_setting(off_time_, MIN_TIME, MAX_TIME, MIP_OFF_TIME);
        break;
    case 'l':
    case 'L':
        logger_ = !logger_;
        break;
    case 'w':
    case 'W':
        change_float_setting(logger_delay_, 0, MAX_TIME, MIP_LOGGER_DELAY);
        break;
    case 'f':
    case 'F':
        flash_ = !flash_;
        break;
    case 'E':
        if(logger_ and logger_delay_ + LOGGER_PULSE_TIME > on_time_) {
            PopupMenu popup("Logger delay must be less than the time with light on", 0,
                true, this, "Cannot start scan");
            popup.event_loop();
            this->redraw();
        } else {
            start_scan();
        }
        break;
    default:
        if(key_count == 1) {
            beep();
        }
        return true;
    }
    set_setting_values();
    set_progress_values();
    return true;
}

bool DCCalibrationMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    Phase old_phase = phase_;
    update_scan(); // Continues even if the terminal is disconnected

    ++heartbeat_timer_count_;
    bool heartbeat = heartbeat_timer_count_ == 100;
    if(heartbeat) {
        heartbeat_timer_count_ = 0;
    }
    if(controller_is_connected) {
        if(heartbeat) {
            set_heartbeat(!heartbeat_);
        }
        if(phase_ != old_phase or (heartbeat and phase_ != PHASE_IDLE)) {
            set_progress_values();
        }
    }
    return true;
}

std::vector<int32_t> DCCalibrationMenu::get_saved_state()
{
    // Times are stored in milliseconds
    return { scale_, trim_, increment_, to_ms(on_time_), to_ms(off_time_), logger_,
        to_ms(logger_delay_), flash_ };
}

bool DCCalibrationMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 8
        or state[0] < 0 or state[0] > 255
        or state[1] < 0 or state[1] > 255
        or state[2] < 1 or state[2] > 255
        or state[3] < to_ms(MIN_TIME) or state[3] > to_ms(MAX_TIME)
        or state[4] < to_ms(MIN_TIME) or state[4] > to_ms(MAX_TIME)
        or state[6] < 0 or state[6] > to_ms(MAX_TIME))
    {
        return false;
    }
    scale_ = state[0];
    trim_ = state[1];
    increment_ = state[2];
    on_time_ = state[3]*0.001f;
    off_time_ = state[4]*0.001f;
    logger_ = state[5] != 0;
    logger_delay_ = state[6]*0.001f;
    flash_ = state[7] != 0;
    set_setting_values(false);
    set_progress_values(false);
    return true;
}

int32_t DCCalibrationMenu::get_version()
{
    return 1;
}

int32_t DCCalibrationMenu::get_supplier_id()
{
    return 0x4C434344; // "DCCL"
}
