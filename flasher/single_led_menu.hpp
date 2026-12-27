#pragma once

#include <vector>

#include <pico/stdlib.h>

#include "menu.hpp"
#include "saved_state.hpp"
#include "single_led_generator.hpp"

class SingleLEDMenu: public SimpleItemValueMenu, public SavedStateSupplierConsumer {
public:
    SingleLEDMenu();
    virtual ~SingleLEDMenu() { }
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
        MIP_EVENTS,
        MIP_RATE,
        MIP_GAPS,
        MIP_MAX_RATE,
        MIP_VDIST,
        MIP_EMPTY_LINE,
        MIP_PIXEL_MODE,
        MIP_ROWCOL,
        MIP_INTENSITY_MODE,
        MIP_INTENSITY,
        MIP_MIN_INTENSITY,
        MIP_MAX_INTENSITY,
        MIP_SCALE,
        MIP_TRIM,
        MIP_TIMING_MODE,
        MIP_FREQUENCY,
        MIP_RUN,
        MIP_EXIT,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    void set_progress_values(bool draw = true);
    void set_setting_values(bool draw = true);

    uint64_t min_interval() const;  // Clock cycles
    double max_rate() const;        // Hz
    void apply_limits();            // On voltage and frequency
    void change_frequency(bool increase, bool fast);
    void start();
    void stop();

    SingleLEDSettings settings_;
    int scale_ = 255;
    int trim_ = 0;

    SingleLEDGenerator generator_;
    bool running_ = false;
    absolute_time_t start_time_ = {};
    unsigned heartbeat_timer_count_ = 0;
};
