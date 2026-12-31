#pragma once

#include "event_menu.hpp"
#include "muon_generator.hpp"

// This has two rates, rather than the frequency that is common to other types of event
class MuonMenu: public EventMenu {
public:
    MuonMenu();
    virtual ~MuonMenu() { }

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
        MIP_COSMICS,
        MIP_MUONS,
        MIP_GAPS,
        MIP_RATE,
        MIP_BUSY,
        MIP_VDIST,
        MIP_EMPTY_LINE,
        MIP_COSMIC_RATE,
        MIP_MUON_RATE,
        MIP_CENTER,
        MIP_DIAMETER,
        MIP_INTENSITY,
        MIP_GRADIENT,
        MIP_SCALE,
        MIP_TRIM,
        MIP_RUN,
        MIP_SAVE,
        MIP_EXIT,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    double busy_fraction() const;   // Of time, that is needed by the board
    float max_cosmic_rate() const;  // Given present rate of muons
    float max_muon_rate() const;    // Given present rate of cosmic rays
    void input_rate(float& rate, float max, int iitem);

    MuonSettings settings_;
    MuonGenerator generator_;
};
