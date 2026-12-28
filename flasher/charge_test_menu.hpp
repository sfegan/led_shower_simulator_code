#pragma once

#include <vector>

#include <pico/stdlib.h>

#include "charge_test_generator.hpp"
#include "menu.hpp"
#include "saved_state.hpp"

// Charge, hold and trigger one pixel with adjustable times, to measure how quickly it
// charges and discharges, and how it leaks when held
class ChargeTestMenu: public SimpleItemValueMenu, public SavedStateSupplierConsumer {
public:
    ChargeTestMenu();
    virtual ~ChargeTestMenu() { }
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
        MIP_CYCLES,
        MIP_CYCLE_TIME,
        MIP_HOLD_NOW,
        MIP_VDIST,
        MIP_EMPTY_LINE,
        MIP_ROWCOL,
        MIP_INTENSITY,
        MIP_DACS,
        MIP_CHARGE,
        MIP_HOLD_MODE,
        MIP_HOLD,
        MIP_LAST_HOLD,
        MIP_SCAN_STEPS,
        MIP_LOGGER,
        MIP_TRIGGER,
        MIP_WAIT,
        MIP_RUN,
        MIP_EXIT,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    void set_progress_values(bool draw = true);
    void set_setting_values(bool draw = true);
    double other_time_ms() const;  // For each cycle, in addition to hold
    double scan_time() const;      // Seconds
    void start();
    void stop();

    ChargeTestSettings settings_;
    int scale_ = 255;
    int trim_ = 0;

    ChargeTestGenerator generator_;
    bool running_ = false;
    absolute_time_t start_time_ = {};
    unsigned heartbeat_timer_count_ = 0;
};
