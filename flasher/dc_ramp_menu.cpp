#include <cmath>

#include "build_date.hpp"
#include "menu.hpp"
#include "input_menu.hpp"
#include "dc_ramp_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr float MIN_RAMP_TIME = 0.1f;  // Seconds
    constexpr float MAX_RAMP_TIME = 1000.0f;
}

DCRampMenu::DCRampMenu() : 
    SimpleItemValueMenu(make_menu_items(), "DC Ramp menu") 
{
    sync_values();
}

void DCRampMenu::sync_values()
{
    unsigned all_gpio = gpio_get_all();
    vdac_ = (all_gpio >> VDAC_BASE_PIN)  & 0x0000FF;
    ar_   = (all_gpio >> ROW_A_BASE_PIN) & 0x00000F;
    ac_   = (all_gpio >> COL_A_BASE_PIN) & 0x00000F;
    set_scale_value(false);
    set_offset_value(false);
    set_ramp_up_time_value(false);
    set_ramp_hold_time_value(false);
    set_ramp_down_time_value(false);
    set_enable_ramp_value(false);
    set_phase_value(false);
    set_time_value(false);
    set_vdac_value(false);
    set_rc_value(false);
}

void DCRampMenu::set_rc_value(bool draw) 
{ 
    rc_to_value_string(menu_items_[MIP_ROWCOL].value, ar_, ac_);
    if(draw)draw_item_value(MIP_ROWCOL);
}

void DCRampMenu::set_scale_value(bool draw) 
{ 
    menu_items_[MIP_SCALE_DAC].value = std::to_string(scale_); 
    if(draw)draw_item_value(MIP_SCALE_DAC);
}

void DCRampMenu::set_offset_value(bool draw) 
{ 
    menu_items_[MIP_TRIM_DAC].value = std::to_string(offset_); 
    if(draw)draw_item_value(MIP_TRIM_DAC);
}

void DCRampMenu::set_ramp_up_time_value(bool draw) 
{ 
    menu_items_[MIP_RAMP_UP].value = std::to_string(ramp_up_time_); 
    if(draw)draw_item_value(MIP_RAMP_UP);
}

void DCRampMenu::set_ramp_hold_time_value(bool draw) 
{ 
    menu_items_[MIP_RAMP_HOLD].value = std::to_string(ramp_hold_time_); 
    if(draw)draw_item_value(MIP_RAMP_HOLD);
}

void DCRampMenu::set_ramp_down_time_value(bool draw) 
{ 
    menu_items_[MIP_RAMP_DOWN].value = std::to_string(ramp_down_time_); 
    if(draw)draw_item_value(MIP_RAMP_DOWN);
}

void DCRampMenu::set_enable_ramp_value(bool draw) 
{ 
    menu_items_[MIP_ENABLE_RAMP].set_onoff(enable_ramp_, ">ENABLE<", "disable");
    if(draw)draw_item_value(MIP_ENABLE_RAMP);
}

void DCRampMenu::set_phase_value(bool draw) 
{
    static const char* name[]= {"OFF", "UP", "HOLD", "DOWN"};
    menu_items_[MIP_PHASE].value = name[phase_]; 
    if(draw)draw_item_value(MIP_PHASE);
}

void DCRampMenu::set_time_value(bool draw) 
{ 
    menu_items_[MIP_TIME].value = std::to_string(time_/100); 
    if(draw)draw_item_value(MIP_TIME);
}

void DCRampMenu::set_vdac_value(bool draw) 
{ 
    menu_items_[MIP_VDAC].value = std::to_string(vdac_); 
    if(draw)draw_item_value(MIP_VDAC);
}

void DCRampMenu::delay()
{
    sleep_us(1);
}

void DCRampMenu::configure_ramp()
{
    gpio_put(DAC_EN_PIN, 0);
    gpio_put(DAC_WR_PIN, 0);
    delay();

    gpio_put_masked(0x000003 << DAC_SEL_BASE_PIN, 1 << DAC_SEL_BASE_PIN);
    gpio_put_masked(0x0000FF << VDAC_BASE_PIN, scale_ << VDAC_BASE_PIN);
    delay();
    gpio_put(DAC_WR_PIN, 1);
    delay();
    gpio_put(DAC_WR_PIN, 0);
    delay();

    gpio_put_masked(0x000003 << DAC_SEL_BASE_PIN, 3 << DAC_SEL_BASE_PIN);
    gpio_put_masked(0x0000FF << VDAC_BASE_PIN, offset_ << VDAC_BASE_PIN);
    delay();
    gpio_put(DAC_WR_PIN, 1);
    delay();
    gpio_put(DAC_WR_PIN, 0);
    delay();

    gpio_put_masked(0x000003 << DAC_SEL_BASE_PIN, 0 << DAC_SEL_BASE_PIN);
    gpio_put_masked(0x0000FF << VDAC_BASE_PIN, 0 << VDAC_BASE_PIN);
    delay();
    gpio_put_masked(0x00000F << ROW_A_BASE_PIN, ar_ << ROW_A_BASE_PIN);
    gpio_put_masked(0x00000F << COL_A_BASE_PIN, ac_ << COL_A_BASE_PIN);
    delay();
    gpio_put(DAC_EN_PIN, 1);
    gpio_put(DAC_WR_PIN, 1);
    gpio_put(TRIG_PIN, 1);
}

void DCRampMenu::unconfigure_ramp()
{
    gpio_put(DAC_EN_PIN, 0);
    gpio_put(DAC_WR_PIN, 0);
    delay();
    gpio_put_masked(0x0000FF << VDAC_BASE_PIN, 0 << VDAC_BASE_PIN);
    gpio_put_masked(0x00000F << ROW_A_BASE_PIN, 0 << ROW_A_BASE_PIN);
    gpio_put_masked(0x00000F << COL_A_BASE_PIN, 0 << COL_A_BASE_PIN);
    delay();
    gpio_put(TRIG_PIN, 0);
}

void DCRampMenu::stop_ramp(bool draw)
{
    enable_ramp_ = false;
    phase_ = 0;
    time_ = 0;
    vdac_ = 0;
    unconfigure_ramp();
    set_enable_ramp_value(draw);
    set_phase_value(draw);
    set_time_value(draw);
    set_vdac_value(draw);
}

std::vector<SimpleItemValueMenu::MenuItem> DCRampMenu::make_menu_items() 
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_PHASE)       = {"Phase", 4, "OFF"};
    menu_items.at(MIP_TIME)        = {"Time (s)", 5, "0"};
    menu_items.at(MIP_VDAC)        = {"Intensity", 3, "0"};

    menu_items.at(MIP_ROWCOL)      = {"Cursors : Change column & row", 3, "A1"};
    menu_items.at(MIP_SCALE_DAC)   = {"</s/>   : Ramp scale", 3, "0"};
    menu_items.at(MIP_TRIM_DAC)    = {"-/o/+   : Ramp offset", 3, "0"};
    menu_items.at(MIP_RAMP_UP)     = {"u       : Ramp-up time (s)", 5, "3.00"};
    menu_items.at(MIP_RAMP_HOLD)   = {"h       : Hold time (s)", 5, "5.00"};
    menu_items.at(MIP_RAMP_DOWN)   = {"d       : Ramp-down time (s)", 5, "3.00"};
    menu_items.at(MIP_ENABLE_RAMP) = {"E       : Enable / disable ramp", 8, "disable"};
    menu_items.at(MIP_EXIT)        = {"Q       : Exit menu", 0, ""};
    return menu_items;
}

bool DCRampMenu::event_loop_starting(int& return_code)
{
    sync_values();
    return true;
}

void DCRampMenu::event_loop_finishing(int& return_code)
{
    // Reached with the ramp running if the user reboots from this menu
    if(enable_ramp_) {
        stop_ramp(false);
    }
}

bool DCRampMenu::controller_connected(int& return_code)
{
    return_code = 0;
    return true;
}

bool DCRampMenu::controller_disconnected(int& return_code)
{
    return_code = 0;
    return true;
}

bool DCRampMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    if(enable_ramp_ == true) {
        switch(key) {
            case 'E':
                stop_ramp();
                break;
            case 'Q':
                stop_ramp(false);
                return_code = 0;
                return false;
            default:
                beep();
        }
        return true;
    }

    if(process_rc_keys(ar_, ac_, key, key_count)) {
        set_rc_value();
        return true;
    }

    switch(key) {
        case '<':
            decrease_value_in_range(scale_, 0, (key_count >= 15 ? 5 : 1), key_count==1);
            set_scale_value();
            break;
        case '>':
            increase_value_in_range(scale_, 255, (key_count >= 15 ? 5 : 1), key_count==1);
            set_scale_value();
            break;
        case 'S':
        case 's':
            InplaceInputMenu::input_value_in_range(scale_, 0, 255, this, MIP_SCALE_DAC);
            set_scale_value();
            break;
        case '-':
            decrease_value_in_range(offset_, 0, (key_count >= 15 ? 5 : 1), key_count==1);
            set_offset_value();
            break;
        case '+':
            increase_value_in_range(offset_, 255, (key_count >= 15 ? 5 : 1), key_count==1);
            set_offset_value();
            break;
        case 'O':
        case 'o':
            InplaceInputMenu::input_value_in_range(offset_, 0, 255, this, MIP_TRIM_DAC);
            set_offset_value();
            break;
        case 'U':
        case 'u':
            InplaceInputMenu::input_value_in_range(ramp_up_time_, MIN_RAMP_TIME, MAX_RAMP_TIME, this, MIP_RAMP_UP, 5);
            set_ramp_up_time_value();
            break;
        case 'H':
        case 'h':
            InplaceInputMenu::input_value_in_range(ramp_hold_time_, 0.0f, MAX_RAMP_TIME, this, MIP_RAMP_HOLD, 5);
            set_ramp_hold_time_value();
            break;
        case 'D':
        case 'd':
            InplaceInputMenu::input_value_in_range(ramp_down_time_, MIN_RAMP_TIME, MAX_RAMP_TIME, this, MIP_RAMP_DOWN, 5);
            set_ramp_down_time_value();
            break;
        case 'E':
            configure_ramp();
            enable_ramp_ = true;
            set_enable_ramp_value();
            break;
        case 'q':
        case 'Q':
            return_code = 0;
            return false;

        default:
        if(key_count==1) {
            beep();
        }
    }

    return true;
}

bool DCRampMenu::process_timer(bool controller_is_connected, int& return_code, absolute_time_t& next_timer)
{
    heartbeat_timer_count_ += 1;
    if(heartbeat_timer_count_ == 100) {
        if(controller_is_connected) {
            set_heartbeat(!heartbeat_);
        }
        heartbeat_timer_count_ = 0;
    }

    if (enable_ramp_ == true){
        time_ += 1;
        set_time_value();
        if (time_ < ramp_up_time_*100){
            phase_ = 1;
            set_phase_value();
            vdac_ = (255 / (ramp_up_time_*100)) * time_;
            gpio_put_masked(0x0000FF << VDAC_BASE_PIN, vdac_ << VDAC_BASE_PIN);
            set_vdac_value();
        }

        if (ramp_up_time_*100 <= time_ and time_ <= ramp_up_time_*100 + ramp_hold_time_*100){
            phase_ = 2;
            set_phase_value();
            vdac_ = 255;
            gpio_put_masked(0x0000FF << VDAC_BASE_PIN, vdac_ << VDAC_BASE_PIN);
            set_vdac_value();
        }

        if (ramp_up_time_*100 + ramp_hold_time_*100 < time_ and ramp_up_time_*100 + ramp_hold_time_*100 + ramp_down_time_*100 > time_){
            phase_ = 3;
            set_phase_value();
            vdac_ = (-255 / (ramp_down_time_*100)) * (time_ - (ramp_up_time_*100 + ramp_hold_time_*100)) + 255;
            gpio_put_masked(0x0000FF << VDAC_BASE_PIN, vdac_ << VDAC_BASE_PIN);
            set_vdac_value();
        }

        if (time_ > ramp_up_time_*100 + ramp_hold_time_*100 + ramp_down_time_*100){
            gpio_put_masked(0x0000FF << VDAC_BASE_PIN, 0);
            stop_ramp();
        }
    }
    return true;
}

std::vector<int32_t> DCRampMenu::get_saved_state()
{
    // Times are stored in milliseconds
    return { scale_, offset_, int32_t(std::lround(ramp_up_time_*1000)),
        int32_t(std::lround(ramp_hold_time_*1000)),
        int32_t(std::lround(ramp_down_time_*1000)) };
}

bool DCRampMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 5
        or state[0] < 0 or state[0] > 255
        or state[1] < 0 or state[1] > 255
        or state[2] < 1000*MIN_RAMP_TIME or state[2] > 1000*MAX_RAMP_TIME
        or state[3] < 0 or state[3] > 1000*MAX_RAMP_TIME
        or state[4] < 1000*MIN_RAMP_TIME or state[4] > 1000*MAX_RAMP_TIME)
    {
        return false;
    }
    scale_ = state[0];
    offset_ = state[1];
    ramp_up_time_ = state[2]*0.001f;
    ramp_hold_time_ = state[3]*0.001f;
    ramp_down_time_ = state[4]*0.001f;
    return true;
}

int32_t DCRampMenu::get_version()
{
    return 0;
}

int32_t DCRampMenu::get_supplier_id()
{
    return 0x504D5244; // "DRMP"
}
