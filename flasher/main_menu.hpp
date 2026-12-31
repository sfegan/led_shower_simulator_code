#pragma once

#include <vector>

#include "calibration_menu.hpp"
#include "charge_test_menu.hpp"
#include "configuration_menu.hpp"
#include "dc_calibration_menu.hpp"
#include "dc_level_menu.hpp"
#include "dc_ramp_menu.hpp"
#include "engineering_menu.hpp"
#include "menu.hpp"
#include "muon_menu.hpp"
#include "burst_menu.hpp"
#include "saved_state.hpp"
#include "single_led_menu.hpp"
#include "spi_test_menu.hpp"
#include "sub_menu.hpp"
#include "two_led_menu.hpp"

class MainMenu: public SimpleItemValueMenu, public SavedStateManager {
public:
    MainMenu();
    virtual ~MainMenu();
    bool process_key_press(int key, int key_count, int& return_code,
        const std::vector<std::string>& escape_sequence_parameters,
        absolute_time_t& next_timer) final;
    bool process_timer(bool controller_is_connected, int& return_code,
        absolute_time_t& next_timer) final;

protected:
    void prepare_for_flash_write() final;
    bool is_core1_running() final;

private:
    enum MenuItemPositions {
        MIP_CONFIGURATION,
        MIP_BOARD_TEST,
        MIP_DC_STAR,
        MIP_PULSED,
        MIP_RESET_BOARD,
        MIP_REBOOT,
#ifdef FLASHER_EMULATOR
        MIP_QUIT_EMULATOR,
#endif
        MIP_NUM_ITEMS // MUST BE LAST ITEM IN LIST
    };

    static std::vector<MenuItem> make_menu_items();

    // Board calibration and test
    EngineeringMenu engineering_menu_;
    SPItestMenu spi_test_menu_;
    ChargeTestMenu charge_test_menu_;
    DCCalibrationMenu dc_calibration_menu_;
    SubMenu board_test_menu_;

    // DC star mode
    DCLevelMenu dc_level_menu_;
    DCRampMenu dc_ramp_menu_;
    SubMenu dc_star_menu_;

    // Pulsed mode
    SingleLEDMenu single_led_menu_;
    TwoLEDMenu two_led_menu_;
    MuonMenu muon_menu_;
    BurstMenu burst_menu_;
    SubMenu pulsed_menu_;

    // Settings
    CalibrationMenu calibration_menu_;
    ConfigurationMenu configuration_menu_;
};
