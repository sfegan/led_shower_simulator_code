#pragma once

#include "event_menu.hpp"
#include "two_led_generator.hpp"

// The settings of only one of the LEDs are shown at a time
class TwoLEDMenu: public EventMenu {
public:
    TwoLEDMenu();
    virtual ~TwoLEDMenu() { }

    std::vector<int32_t> get_saved_state() final;
    bool set_saved_state(const std::vector<int32_t>& state) final;
    int32_t get_version() final;
    int32_t get_supplier_id() final;

protected:
    KeyResult process_setting_key(int key, int key_count) final;
    void set_first_pixel(int row, int col) final;
    void limit_settings() final;
    uint64_t min_interval(uint32_t clock_hz) const final;
    const char* reason_not_to_start() const final;
    void start_dispatcher(uint32_t clock_hz, uint64_t min_interval, uint32_t seed) final;
    void set_setting_values(bool draw = true) final;
    void set_progress_values(bool draw = true) final;

private:
    enum MenuItemPositions {
        MIP_EVENTS,
        MIP_RATE,
        MIP_MAX_RATE,
        MIP_VDIST,
        MIP_EMPTY_LINE,
        MIP_LED,
        MIP_PIXEL,
        MIP_INTENSITY,
        MIP_INTENSITY_RANGE,
        MIP_DACS,
        MIP_DELAY,
        MIP_DELAY_RANGE,
        MIP_TIMING_MODE,
        MIP_FREQUENCY,
        MIP_RUN,
        MIP_SAVE,
        MIP_EXIT,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    TwoLEDSettings::LED& led() { return settings_.leds[iled_]; }
    std::string led_pixel_name(int iled) const;
    std::string led_intensity_name(int iled) const;
    std::string led_vdist(int iled) const;
    // Shows "a / b" with the value of the LED being changed in reverse video
    void set_pair_value(int iitem, const std::string& a, const std::string& b);
    bool process_cursor_keys(int key, int key_count);
    void change_delay(int& delay, int min, int max, int iitem);

    TwoLEDSettings settings_;
    int iled_ = 0;                  // LED whose settings are shown
    TwoLEDGenerator generator_;
};
