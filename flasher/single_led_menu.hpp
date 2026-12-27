#pragma once

#include "event_menu.hpp"
#include "single_led_generator.hpp"

class SingleLEDMenu: public EventMenu {
public:
    SingleLEDMenu();
    virtual ~SingleLEDMenu() { }

    std::vector<int32_t> get_saved_state() final;
    bool set_saved_state(const std::vector<int32_t>& state) final;
    int32_t get_version() final;
    int32_t get_supplier_id() final;

protected:
    KeyResult process_setting_key(int key, int key_count) final;
    void set_first_pixel(int row, int col) final;
    void limit_settings() final;
    EventCost event_cost() const final;
    EventGenerator& configure_generator(uint32_t clock_hz, uint64_t min_interval,
        uint32_t seed) final;
    void set_setting_values(bool draw = true) final;
    void set_progress_values(bool draw = true) final;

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

    SingleLEDSettings settings_;
    SingleLEDGenerator generator_;
};
