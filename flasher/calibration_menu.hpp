#pragma once

#include <vector>

#include "calibration_table.hpp"
#include "menu.hpp"
#include "saved_state.hpp"

// Show and change the calibration coefficients of each pixel, and transfer them as text
// files by copy and paste in the terminal
class CalibrationMenu: public SimpleItemValueMenu, public SavedStateSupplierConsumer {
public:
    CalibrationMenu();
    virtual ~CalibrationMenu() { }
    bool event_loop_starting(int& return_code) final;
    bool process_key_press(int key, int key_count, int& return_code,
        const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer) final;
    bool process_timer(bool controller_is_connected, int& return_code, absolute_time_t& next_timer) final;

    std::vector<int32_t> get_saved_state() final;
    bool set_saved_state(const std::vector<int32_t>& state) final;
    int32_t get_version() final;
    int32_t get_supplier_id() final;

private:
    enum MenuItemPositions {
        MIP_STATUS,
        MIP_EMPTY_LINE_1,
        MIP_ROWCOL,
        MIP_DELAY_OFFSET,
        MIP_UPLOAD,
        MIP_EXPORT,
        MIP_SAVE,
        MIP_EXIT,
        MIP_EMPTY_LINE_2,
        MIP_NOTE,
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    void set_values(bool draw = true);
    void change_coefficient(Coefficient coefficient, int iitem);
    void upload_file();
    void export_file(Coefficient coefficient);

    int row_ = 0;
    int col_ = 0;
    CalibrationTable table_;
    bool changed_ = false;      // Since saved or loaded
};
