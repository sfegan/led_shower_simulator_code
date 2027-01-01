#pragma once

#include <vector>

#include "menu.hpp"
#include "saved_state.hpp"

// Settings that describe the hardware, which are used by all of the other menus
class ConfigurationMenu: public SimpleItemValueMenu, public SavedStateSupplierConsumer {
public:
    explicit ConfigurationMenu(Menu& calibration_menu);
    virtual ~ConfigurationMenu() { }
    bool process_key_press(int key, int key_count, int& return_code,
        const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer) final;
    bool process_timer(bool controller_is_connected, int& return_code, absolute_time_t& next_timer) final;

    std::vector<int32_t> get_saved_state() final;
    bool set_saved_state(const std::vector<int32_t>& state) final;
    int32_t get_version() final;
    int32_t get_supplier_id() final;

private:
    enum MenuItemPositions {
        MIP_BOARD_VERSION,
        MIP_REFERENCE,
        MIP_DAC_SETTLE,
        MIP_CHARGE,
        MIP_DISCONNECT,
        MIP_TRIGGER,
        MIP_DELAY_SETTLE,
        MIP_SPI_CLOCK,
        MIP_DEFAULTS,
        MIP_CALIBRATION,
        MIP_SAVE,
        MIP_EXIT,
        MIP_EMPTY_LINE,
        MIP_NOTE,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    Menu& calibration_menu_;

    void set_values(bool draw = true);
    void change_time(uint32_t& time_ns, int32_t min_ns, int iitem);
};
