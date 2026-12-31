#pragma once

#include <vector>

#include <pico/stdlib.h>

#include "menu.hpp"
#include "saved_state.hpp"

// Scan the MAIN DAC with one pixel in DC mode, turning the light off between
// steps, so that the LED current or brightness can be measured at each step.
//
// Optionally, for each step, a number of pulses are sent to an external data logger while
// the light is on, and a bright flash is made just before the light comes on,
// so that the steps can be identified in the data of a camera.
class DCCalibrationMenu: public SimpleItemValueMenu, public SavedStateSupplierConsumer {
public:
    DCCalibrationMenu();
    virtual ~DCCalibrationMenu() { }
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
        MIP_PHASE,
        MIP_MAIN,
        MIP_VDIST,
        MIP_TIME_LEFT,
        MIP_VRANGE,
        MIP_VSTEP,
        MIP_EMPTY_LINE,
        MIP_ROWCOL,
        MIP_SCALE,
        MIP_TRIM,
        MIP_INCREMENT,
        MIP_ON_TIME,
        MIP_OFF_TIME,
        MIP_LOGGER,
        MIP_FLASH,
        MIP_SCAN,
        MIP_SAVE,
        MIP_EXIT,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    enum Phase { PHASE_IDLE, PHASE_OFF, PHASE_ON };

    static std::vector<MenuItem> make_menu_items();

    void set_progress_values(bool draw = true);
    void set_setting_values(bool draw = true);

    int max_logger_pulses() const;
    float next_logger_time() const; // Seconds after light on
    int last_main() const; // Last step of scan, limited by maximum voltage
    void start_scan();
    void stop_scan();
    void start_step();
    void finish_step();
    void update_scan();
    void change_float_setting(float& setting, float min, float max, int iitem);

    // Settings
    int row_ = 0;
    int col_ = 0;
    int scale_ = 128;
    int trim_ = 140;
    int increment_ = 1;
    float on_time_ = 1.0;       // Seconds
    float off_time_ = 0.5;
    int num_logger_pulses_ = 0; // At each step, zero for none
    bool flash_ = false;

    // Progress of scan
    Phase phase_ = PHASE_IDLE;
    int main_ = 0;
    absolute_time_t phase_start_ = {};
    absolute_time_t logger_start_ = {};
    int logger_pulses_sent_ = 0;
    bool logger_high_ = false;
    unsigned heartbeat_timer_count_ = 0;
};
