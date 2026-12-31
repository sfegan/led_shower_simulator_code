#pragma once

#include "event_menu.hpp"
#include "burst_generator.hpp"

// Periodic pulses from one pixel, as fast as the board allows, for example to test the
// dead time and buffers of a camera
class BurstMenu: public EventMenu {
public:
    BurstMenu();
    virtual ~BurstMenu() { }

    std::vector<int32_t> get_saved_state() final;
    bool set_saved_state(const std::vector<int32_t>& state) final;
    int32_t get_version() final;
    int32_t get_supplier_id() final;

protected:
    KeyResult process_setting_key(int key, int key_count) final;
    void set_first_pixel(int row, int col) final;
    void limit_settings() final;
    uint64_t min_interval(uint32_t clock_hz) const final;
    void start_dispatcher(uint32_t clock_hz, uint64_t min_interval, uint32_t seed) final;
    uint32_t num_events_to_do() const final { return settings_.num_pulses; }
    void set_setting_values(bool draw = true) final;
    void set_progress_values(bool draw = true) final;

private:
    enum MenuItemPositions {
        MIP_EVENTS,
        MIP_GAPS,
        MIP_MAX_RATE,
        MIP_VDIST,
        MIP_EMPTY_LINE,
        MIP_ROWCOL,
        MIP_INTENSITY,
        MIP_SCALE,
        MIP_TRIM,
        MIP_TRIGGER,
        MIP_FREQUENCY,
        MIP_PERIOD,
        MIP_NUM_PULSES,
        MIP_DROP_DAC_ENABLE,
        MIP_DELAY,
        MIP_RUN,
        MIP_SAVE,
        MIP_EXIT,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    BurstSettings settings_;
    BurstGenerator generator_;
};
