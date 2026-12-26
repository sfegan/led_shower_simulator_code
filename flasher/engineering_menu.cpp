#include <cmath>

#include <hardware/adc.h>

#include "board.hpp"
#include "build_date.hpp"
#include "menu.hpp"
#include "pixel_keys.hpp"
#include "input_menu.hpp"
#include "engineering_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

EngineeringMenu::EngineeringMenu() : 
    SimpleItemValueMenu(make_menu_items(), "Engineering menu") 
{
    sync_values();
}

bool EngineeringMenu::event_loop_starting(int& return_code)
{
    sync_values();
    return true;
}

void EngineeringMenu::sync_values()
{
    auto state = board::read_state();
    vdac_       = state.dac_bus;
    ar_         = state.row;
    ac_         = state.col;
    trig_       = state.trigger;
    dac_e_      = state.dac_enable;
    dac_wr_     = state.dac_write;
    dac_sel_    = state.dac_select;
    spi_clk_    = state.spi_clk;
    spi_dout_   = state.spi_dout;
    spi_col_en_ = state.spi_col_enable;
    spi_all_en_ = state.spi_all_enable;
    spare_gpio_ = state.logger_output;
    led_int_    = gpio_get(PICO_DEFAULT_LED_PIN);
    set_vdac_value(false);
    set_rc_value(false);
    set_dac_e_value(false);
    set_trig_value(false);
    set_led_value(false);
    set_dac_wr_value(false);
    set_dac_sel_value(false);
    set_spi_clk_value(false);
    set_spi_dout_value(false);
    set_spi_col_en_value(false);
    set_spi_all_en_value(false);
    set_spare_gpio_value(false);
    set_measured_temp_value(false);
}

void EngineeringMenu::set_vdac_value(bool draw) 
{ 
    menu_items_[MIP_VDAC].value = std::to_string(vdac_); 
    if(draw)draw_item_value(MIP_VDAC);
}

void EngineeringMenu::set_rc_value(bool draw) 
{ 
    menu_items_[MIP_ROWCOL].set_value(pixel_name(ar_, ac_));
    if(draw)draw_item_value(MIP_ROWCOL);
}

void EngineeringMenu::set_dac_e_value(bool draw) 
{ 
    menu_items_[MIP_DAC_EN].set_onoff(dac_e_);
    if(draw)draw_item_value(MIP_DAC_EN);
}

void EngineeringMenu::set_trig_value(bool draw) 
{ 
    menu_items_[MIP_TOGGLE_TRIG].set_onoff(trig_);
    if(draw)draw_item_value(MIP_TOGGLE_TRIG); 
}

void EngineeringMenu::set_led_value(bool draw) 
{ 
    menu_items_[MIP_LED].set_onoff(led_int_);
    if(draw)draw_item_value(MIP_LED); 
}

void EngineeringMenu::set_dac_wr_value(bool draw) 
{ 
    menu_items_[MIP_DAC_WR].set_onoff(dac_wr_);
    if(draw)draw_item_value(MIP_DAC_WR); 
}

void EngineeringMenu::set_dac_sel_value(bool draw) 
{ 
    static const char* name[]= {"MAIN", "SCALE", "SPARE", "TRIM"};
    menu_items_[MIP_DAC_SEL].value = name[dac_sel_]; 
    if(draw)draw_item_value(MIP_DAC_SEL);
}

void EngineeringMenu::set_spi_clk_value(bool draw) 
{ 
    menu_items_[MIP_SPI_CLK].set_onoff(spi_clk_);
    if(draw)draw_item_value(MIP_SPI_CLK); 
}

void EngineeringMenu::set_spi_dout_value(bool draw) 
{ 
    menu_items_[MIP_SPI_DOUT].set_onoff(spi_dout_);
    if(draw)draw_item_value(MIP_SPI_DOUT); 
}

void EngineeringMenu::set_spi_col_en_value(bool draw) 
{ 
    menu_items_[MIP_SPI_COL_EN].set_onoff(spi_col_en_);
    if(draw)draw_item_value(MIP_SPI_COL_EN); 
}

void EngineeringMenu::set_spi_all_en_value(bool draw) 
{ 
    menu_items_[MIP_SPI_ALL_EN].set_onoff(spi_all_en_);
    if(draw)draw_item_value(MIP_SPI_ALL_EN); 
}

void EngineeringMenu::set_spare_gpio_value(bool draw)
{
    menu_items_[MIP_SPARE_GPIO].set_onoff(spare_gpio_);
    if(draw)draw_item_value(MIP_SPARE_GPIO);
}

void EngineeringMenu::set_measured_temp_value(bool draw) 
{ 
    if(measure_temp_) {
        constexpr float ADC_REF_VOLTAGE = 3.3f;
        constexpr float C0 = (27.0f + 0.706/0.001721f)*10.0f;
        constexpr float C1 = ADC_REF_VOLTAGE/4096.0f/0.001721f*10.0f;
        uint16_t result = adc_read();
        float temp = floor(C0 - float(result) * C1) * 0.1f;
        menu_items_[MIP_TEMPERATURE].value = std::to_string(temp); 
    } else {
       menu_items_[MIP_TEMPERATURE].value = "off"; 
    }
    if(draw)draw_item_value(MIP_TEMPERATURE); 
}

std::vector<SimpleItemValueMenu::MenuItem> EngineeringMenu::make_menu_items() 
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_ROWCOL)      = {"Cursors : Change column & row", 3, "A1"};

    menu_items.at(MIP_VDAC)        = {"</S/>   : Decrease/Set/Increase DAC setting", 3, "0"};
    menu_items.at(MIP_ZERO_VDAC)   = {"Z       : Zero DAC setting", 0, ""};
    menu_items.at(MIP_DAC_EN)      = {"V       : Toggle DAC voltage distribution", 4, "off"};
    menu_items.at(MIP_DAC_SEL)     = {"C       : Cycle between DACs", 5, "MAIN"};
    menu_items.at(MIP_DAC_WR)      = {"W       : Toggle DAC write enable", 4, "off"};

    menu_items.at(MIP_TOGGLE_TRIG) = {"T       : Toggle trigger", 4, "off"};
    menu_items.at(MIP_PULSE_TRIG)  = {"P       : Pulse trigger", 0, ""};

    menu_items.at(MIP_SPI_CLK)     = {"K       : Toggle SPI clock", 4, "off"};
    menu_items.at(MIP_SPI_DOUT)    = {"D       : Toggle SPI data out", 4, "off"};
    menu_items.at(MIP_SPI_COL_EN)  = {"R       : Toggle SPI row/col enable", 4, "off"};
    menu_items.at(MIP_SPI_ALL_EN)  = {"A       : Toggle SPI all enable", 4, "off"};

    menu_items.at(MIP_SPARE_GPIO)  = {"G       : Toggle spare GPIO / data logger (GPIO22)", 4, "off"};

    menu_items.at(MIP_LED)         = {"L       : Toggle Raspberry-Pi Pico on-board LED", 4, "off"};
    menu_items.at(MIP_TEMPERATURE) = {"m       : Measure Pico on-board temperature", 4, ""};

    menu_items.at(MIP_EXIT)        = {"q       : Exit menu", 0, ""};
    return menu_items;
}

bool EngineeringMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters,
    absolute_time_t& next_timer)
{
    if(process_pixel_keys(ar_, ac_, key, key_count)) {
        board::select_pixel(ar_, ac_);
        set_rc_value();
        return true;
    }

    switch(key) {
    case '>':
        increase_value_in_range(vdac_, 255, (key_count >= 15 ? 5 : 1), key_count==1);
        board::set_dac_bus(vdac_);
        set_vdac_value();
        break;
    case '<':
        decrease_value_in_range(vdac_, 0, (key_count >= 15 ? 5 : 1), key_count==1);
        board::set_dac_bus(vdac_);
        set_vdac_value();
        break;
    case 'S':
        if(InplaceInputMenu::input_value_in_range(vdac_, 0, 255, this, MIP_VDAC, 3)) {
            board::set_dac_bus(vdac_);
        }
        set_vdac_value(true);
        break;
    case 'Z':
        vdac_ = 0;
        board::set_dac_bus(vdac_);
        set_vdac_value();
        break;
    case 'V':
        dac_e_ = !dac_e_;
        board::set_dac_enable(dac_e_);
        set_dac_e_value();
        break;
    case 'W':
        dac_wr_ = !dac_wr_;
        board::set_dac_write(dac_wr_);
        set_dac_wr_value();
        break;
    case 'C':
    case 3: // ctrl-c
        dac_wr_ = false; // make sure DAC_WR is OFF when user changes selected DAC
        board::set_dac_write(false);
        set_dac_wr_value();
        dac_sel_ = (dac_sel_+1) % 4;
        if(key!=3 and dac_sel_== 2) {
            dac_sel_ = 3;
        }
        board::select_dac(board::DAC(dac_sel_));
        set_dac_sel_value();
        break;

    case 'T':
        trig_ = !trig_;
        board::set_trigger(trig_);
        set_trig_value();
        break;
    case 'P':
        board::pulse_trigger();
        trig_ = 1;
        set_trig_value();
        sleep_ms(100);
        trig_ = 0;
        set_trig_value();
        break;

    case 'K':
        spi_clk_ = !spi_clk_;
        board::set_spi_clk(spi_clk_);
        set_spi_clk_value();
        break;
    case 'D':
        spi_dout_ = !spi_dout_;
        board::set_spi_dout(spi_dout_);
        set_spi_dout_value();
        break;
    case 'R':
        spi_col_en_ = !spi_col_en_;
        board::set_spi_col_enable(spi_col_en_);
        set_spi_col_en_value();
        break;
    case 'A':
        spi_all_en_ = !spi_all_en_;
        board::set_spi_all_enable(spi_all_en_);
        set_spi_all_en_value();
        break;

    case 'G':
        spare_gpio_ = !spare_gpio_;
        // Driven high when on, and an input, pulled low, when off
        if(spare_gpio_) {
            board::enable_logger_output(true);
            board::set_logger_output(true);
        } else {
            board::enable_logger_output(false);
        }
        set_spare_gpio_value();
        break;

    case 'L':
        led_int_ = !led_int_;
        gpio_put(PICO_DEFAULT_LED_PIN, led_int_ ? 1 : 0);
        set_led_value();
        break;
    case 'm':
        measure_temp_ = !measure_temp_;
        set_measured_temp_value(true);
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

bool EngineeringMenu::process_timer(bool controller_is_connected, int& return_code, 
    absolute_time_t& next_timer)
{
    heartbeat_timer_count_ += 1;
    if(heartbeat_timer_count_ == 100) {
        if(controller_is_connected) {
            set_heartbeat(!heartbeat_);
            if(measure_temp_) {
                set_measured_temp_value(true);
            }
        }
        heartbeat_timer_count_ = 0;
    }

    return true;
}
