#pragma once

#include <vector>

#include <pico/stdlib.h>

#include "menu.hpp"
#include "saved_state.hpp"

// Light one pixel at a steady level, set as a voltage or through the individual
// DACs, e.g. to measure the LED current or brightness as a function of voltage
class DCLevelMenu: public SimpleItemValueMenu, public SavedStateSupplierConsumer {
public:
    DCLevelMenu();
    virtual ~DCLevelMenu() { }
    bool event_loop_starting(int& return_code) final;
    void event_loop_finishing(int& return_code) final;
    bool process_key_press(int key, int key_count, int& return_code,
        const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer) final;
    bool process_timer(bool controller_is_connected, int& return_code, absolute_time_t& next_timer) final;

    std::vector<int32_t> get_saved_state() final;
    bool set_saved_state(const std::vector<int32_t>& state) final;
    int32_t get_version() final;
    int32_t get_supplier_id() final;

private:
    enum MenuItemPositions {
        MIP_VDIST,
        MIP_STEP,
        MIP_ON_TIME,
        MIP_EMPTY_LINE,
        MIP_ROWCOL,
        MIP_VOLTAGE,
        MIP_MAIN,
        MIP_SCALE,
        MIP_TRIM,
        MIP_ZERO,
        MIP_LIGHT,
        MIP_SAVE,
        MIP_EXIT,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    void set_values(bool draw = true);
    void set_on_time_value(bool draw = true);

    // Change the DACs, unless the voltage would be too high
    bool change_dacs(int main, int scale, int trim);
    void write_dacs();
    void set_light(bool on);

    int row_ = 0;
    int col_ = 0;
    int main_ = 0;
    int scale_ = 128;   // Steps of 19.5mV
    int trim_ = 140;    // 5.5V, a little below where LEDs start to conduct
    bool light_ = false;
    absolute_time_t light_on_time_ = {};
    unsigned heartbeat_timer_count_ = 0;
};
