#pragma once

#include <string>
#include <vector>

#include <pico/stdlib.h>

#include "menu.hpp"
#include "saved_state.hpp"

// Base of the menus for each type of pulsed event. It starts and stops the events
// and handles the settings that are common to all types: the SCALE and TRIM DACs
// and the frequency.
class EventMenu: public SimpleItemValueMenu, public SavedStateSupplierConsumer {
public:
    // Position in the menu of the values that this class allows to be typed in
    struct CommonItems {
        int scale;
        int trim;
        int frequency;
    };

    EventMenu(const std::vector<MenuItem>& menu_items, const std::string& title,
        const CommonItems& common_items);
    virtual ~EventMenu();
    bool event_loop_starting(int& return_code) final;
    void event_loop_finishing(int& return_code) final;
    bool process_key_press(int key, int key_count, int& return_code,
        const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer) final;
    bool process_timer(bool controller_is_connected, int& return_code, absolute_time_t& next_timer) final;

protected:
    enum KeyResult { KEY_UNKNOWN, KEY_REFUSED, KEY_ACCEPTED };

    // For each type of event to implement
    virtual KeyResult process_setting_key(int key, int key_count) = 0;
    virtual void set_first_pixel(int row, int col) = 0;  // On opening the menu
    virtual void limit_settings() = 0;                   // DACs and pixels
    virtual uint64_t min_interval(uint32_t clock_hz) const = 0;  // Clock cycles
    virtual uint32_t num_events_to_do() const { return 0; }     // Zero if no limit
    virtual const char* reason_not_to_start() const { return nullptr; }
    virtual void start_dispatcher(uint32_t clock_hz, uint64_t min_interval, uint32_t seed) = 0;
    virtual void set_setting_values(bool draw = true) = 0;
    virtual void set_progress_values(bool draw = true) = 0;

    double max_rate() const;            // Hz
    int max_main_dac() const;
    std::string vdist(int main) const;
    std::string frequency() const;
    void apply_limits();

    static std::string format_value(const char* format, double value);
    static std::string format_rate(double rate);

    static constexpr float MIN_FREQUENCY = 0.1f; // Hz

    // Settings
    int scale_ = 255;
    int trim_ = 0;
    bool poisson_ = false;              // Otherwise periodic
    float frequency_ = 100;             // Hz

    // Progress, which is left on display after events are stopped
    bool running_ = false;
    std::string num_events_ = "-";
    std::string num_marked_ = "-";      // Those of a special type
    std::string num_unmarked_ = "-";    // All others
    std::string num_gaps_ = "-";
    std::string average_rate_ = "-";

private:
    void change_frequency(bool increase, bool fast);
    void update_progress();
    void start();
    void stop();

    CommonItems common_items_;
    absolute_time_t start_time_ = {};
    int selected_row_ = 0;              // On board, to restore after events
    int selected_col_ = 0;
    unsigned heartbeat_timer_count_ = 0;
};
