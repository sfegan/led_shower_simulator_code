#include <algorithm>
#include <cmath>
#include <cstdio>

#include "board.hpp"
#include "build_date.hpp"
#include "menu.hpp"
#include "save_popup.hpp"
#include "pixel_keys.hpp"
#include "input_menu.hpp"
#include "dc_level_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    std::string format_value(const char* format, double value)
    {
        char buffer[20];
        snprintf(buffer, sizeof(buffer), format, value);
        return buffer;
    }
}

DCLevelMenu::DCLevelMenu() :
    SimpleItemValueMenu(make_menu_items(), "Single channel fixed level")
{
    set_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> DCLevelMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_VDIST)   = {"VDIST calculated from DACs (V)", 6, ""};
    menu_items.at(MIP_STEP)    = {"VDIST step size of MAIN DAC (mV)", 6, ""};
    menu_items.at(MIP_ON_TIME) = {"Time since light on or changed (s)", 6, ""};

    menu_items.at(MIP_ROWCOL)  = {"Cursors : Change column & row", 3, ""};
    menu_items.at(MIP_VOLTAGE) = {"v       : Set VDIST (V), by changing MAIN DAC", 6, ""};
    menu_items.at(MIP_MAIN)    = {"</m/>   : MAIN DAC (level)", 3, ""};
    menu_items.at(MIP_SCALE)   = {"s       : SCALE DAC (step size)", 3, ""};
    menu_items.at(MIP_TRIM)    = {"-/t/+   : TRIM DAC (offset)", 3, ""};
    menu_items.at(MIP_ZERO)    = {"z       : Zero MAIN DAC", 0, ""};
    menu_items.at(MIP_LIGHT)   = {"L       : Turn light on / off", 4, ""};
    menu_items.at(MIP_SAVE)    = {"Ctrl-w  : Save settings of this menu to flash", 0, ""};
    menu_items.at(MIP_EXIT)    = {"q       : Turn light off and exit menu", 0, ""};
    return menu_items;
}

void DCLevelMenu::set_values(bool draw)
{
    menu_items_[MIP_VDIST].set_value(
        format_value("%.3f", board::calculate_vdist(main_, scale_, trim_)));
    menu_items_[MIP_STEP].set_value(format_value("%.1f", 1000*board::main_dac_step(scale_)));
    menu_items_[MIP_ROWCOL].set_value(pixel_name(row_, col_));
    menu_items_[MIP_MAIN].set_value(std::to_string(main_));
    menu_items_[MIP_SCALE].set_value(std::to_string(scale_));
    menu_items_[MIP_TRIM].set_value(std::to_string(trim_));
    menu_items_[MIP_LIGHT].set_onoff(light_);
    if(draw) {
        for(auto item : { MIP_VDIST, MIP_STEP, MIP_ROWCOL, MIP_VOLTAGE, MIP_MAIN,
                MIP_SCALE, MIP_TRIM, MIP_LIGHT }) {
            draw_item_value(item);
        }
    }
    set_on_time_value(draw);
}

void DCLevelMenu::set_on_time_value(bool draw)
{
    menu_items_[MIP_ON_TIME].set_value(light_ ? std::to_string(
        absolute_time_diff_us(light_on_time_, get_absolute_time())/1000000) : "-");
    if(draw)draw_item_value(MIP_ON_TIME);
}

void DCLevelMenu::write_dacs()
{
    board::write_all_dacs(main_, scale_, trim_);
    light_on_time_ = get_absolute_time();
}

bool DCLevelMenu::change_dacs(int main, int scale, int trim)
{
    if(main < 0 or main > 255 or scale < 0 or scale > 255 or trim < 0 or trim > 255
            or board::calculate_vdist(main, scale, trim) > board::MAX_LINEAR_VDIST) {
        beep();
        return false;
    }
    bool only_main = scale == scale_ and trim == trim_;
    main_ = main;
    scale_ = scale;
    trim_ = trim;
    if(only_main) {
        // Step directly to the new level without any interruption in the light
        board::write_dac(board::DAC::MAIN, main_);
        light_on_time_ = get_absolute_time();
    } else {
        write_dacs();
    }
    return true;
}

void DCLevelMenu::set_light(bool on)
{
    if(on) {
        board::select_pixel(row_, col_);
        write_dacs();
        board::start_dc();
    } else {
        board::stop_dc();
    }
    light_ = on;
}

bool DCLevelMenu::event_loop_starting(int& return_code)
{
    // Lines may have been left on by the engineering menu
    board::outputs_off();
    auto state = board::read_state();
    row_ = state.row;
    col_ = state.col;
    main_ = std::min(main_, board::max_main_dac(scale_, trim_)); // Reference may have changed
    light_ = false;
    set_values(false);
    return true;
}

void DCLevelMenu::event_loop_finishing(int& return_code)
{
    set_light(false);
    board::write_dac(board::DAC::MAIN, 0);
}

bool DCLevelMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    if(process_pixel_keys(row_, col_, key, key_count)) {
        // Turn off while changing the address, so that no other pixel is lit
        bool light = light_;
        set_light(false);
        board::select_pixel(row_, col_);
        if(light) {
            set_light(true);
        }
        set_values();
        return true;
    }

    int step = key_count >= 15 ? 5 : 1;
    switch(key) {
    case '<':
        change_dacs(main_ > 0 ? std::max(main_-step, 0) : -1, scale_, trim_);
        break;
    case '>':
        change_dacs(main_ < 255 ? std::min(main_+step, 255) : 256, scale_, trim_);
        break;
    case '-':
        change_dacs(main_, scale_, trim_ > 0 ? std::max(trim_-step, 0) : -1);
        break;
    case '+':
        change_dacs(main_, scale_, trim_ < 255 ? std::min(trim_+step, 255) : 256);
        break;
    case 'z':
    case 'Z':
        change_dacs(0, scale_, trim_);
        break;
    case 'm':
    case 'M':
        {
            int value = main_;
            if(InplaceInputMenu::input_value_in_range(value, 0, 255, this, MIP_MAIN)) {
                change_dacs(value, scale_, trim_);
            }
        }
        break;
    case 's':
    case 'S':
        {
            int value = scale_;
            if(InplaceInputMenu::input_value_in_range(value, 0, 255, this, MIP_SCALE)) {
                change_dacs(main_, value, trim_);
            }
        }
        break;
    case 't':
    case 'T':
        {
            int value = trim_;
            if(InplaceInputMenu::input_value_in_range(value, 0, 255, this, MIP_TRIM)) {
                change_dacs(main_, scale_, value);
            }
        }
        break;
    case 'v':
    case 'V':
        {
            // Accept only what can be reached without changing SCALE and TRIM
            float value = 0;
            if(InplaceInputMenu::input_value_in_range(value,
                    board::calculate_vdist(0, scale_, trim_),
                    std::min(board::calculate_vdist(255, scale_, trim_), board::MAX_LINEAR_VDIST),
                    this, MIP_VOLTAGE, 6) and scale_ > 0) {
                int main = std::lround((value - board::calculate_vdist(0, scale_, trim_))
                    / board::main_dac_step(scale_));
                if(board::calculate_vdist(main, scale_, trim_) > board::MAX_LINEAR_VDIST) {
                    --main; // Rounded up past the limit
                }
                change_dacs(main, scale_, trim_);
            }
        }
        break;
    case 'l':
    case 'L':
        set_light(!light_);
        break;
    case 23: /* ctrl-w */
        if(not light_) { // The light would have to go out while writing
            save_state_with_popup(*this, this);
        } else if(key_count == 1) {
            beep();
        }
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
    set_values();
    return true;
}

bool DCLevelMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    heartbeat_timer_count_ += 1;
    if(heartbeat_timer_count_ == 100) {
        if(controller_is_connected) {
            set_heartbeat(!heartbeat_);
            set_on_time_value();
        }
        heartbeat_timer_count_ = 0;
    }
    return true;
}

std::vector<int32_t> DCLevelMenu::get_saved_state()
{
    return { main_, scale_, trim_ };
}

bool DCLevelMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 3) {
        return false;
    }
    for(auto value : state) {
        if(value < 0 or value > 255) {
            return false;
        }
    }
    if(board::calculate_vdist(state[0], state[1], state[2]) > board::MAX_LINEAR_VDIST) {
        return false;
    }
    main_ = state[0];
    scale_ = state[1];
    trim_ = state[2];
    set_values(false);
    return true;
}

int32_t DCLevelMenu::get_version()
{
    return 0;
}

int32_t DCLevelMenu::get_supplier_id()
{
    return 0x564C4344; // "DCLV"
}
