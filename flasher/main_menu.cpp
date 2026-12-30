#include "board.hpp"
#include "build_date.hpp"
#include "menu.hpp"
#include "main_menu.hpp"
#include "keypress_menu.hpp"
#include "event_dispatcher.hpp"
#include "popup_menu.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Identifies settings in flash as belonging to this program
    constexpr uint32_t APPLICATION_ID = 0x4D53534C; // "LSSM"
}

#define WRITEVAL(x) \
    { \
        char buffer[80]; \
        sprintf(buffer, "%-20s : %d\n\r", #x, x); \
        puts_raw_nonl(buffer); \
    }

std::vector<SimpleItemValueMenu::MenuItem> MainMenu::make_menu_items() {
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_BOARD_TEST)  = {"C       : Board calibration and test menu", 0, ""};
    menu_items.at(MIP_DC_STAR)     = {"d       : DC star mode menu", 0, ""};
    menu_items.at(MIP_PULSED)      = {"p       : Pulsed mode menu", 0, ""};
    menu_items.at(MIP_CONFIGURATION) = {"S       : Settings menu", 0, ""};
    menu_items.at(MIP_RESET_BOARD) = {"i       : Reinitialise board (outputs off, zero DACs and delays)", 0, ""};
    menu_items.at(MIP_SAVE)        = {"Ctrl-w  : Save settings to flash", 0, ""};
    menu_items.at(MIP_REBOOT)      = {"Ctrl-b  : Reboot flasher (press and hold)", 0, ""};
#ifdef FLASHER_EMULATOR
    // The key is handled by the emulator itself, so it works in all menus
    menu_items.at(MIP_QUIT_EMULATOR) = {"Ctrl-]  : Quit emulator", 0, ""};
#endif
    return menu_items;
}

MainMenu::MainMenu():
    SimpleItemValueMenu(make_menu_items(), std::string("LLR flasher : Main menu (Build ")+BuildDate::latest_build_date+")"),
    SavedStateManager(APPLICATION_ID),
    // Keys for calibration and test menus are upper case, as a reminder that they
    // control the board directly
    board_test_menu_("Board calibration and test", {
        {'E', "Engineering menu", &engineering_menu_},
        {'S', "SPI test menu", &spi_test_menu_},
        {'H', "Charge and hold test", &charge_test_menu_},
        {'D', "DC star mode calibration", &dc_calibration_menu_}}),
    dc_star_menu_("DC star mode", {
        {'f', "Single channel fixed level", &dc_level_menu_},
        {'r', "Single channel ramp", &dc_ramp_menu_}}),
    pulsed_menu_("Pulsed mode", {
        {'1', "Single LED events", &single_led_menu_},
        {'2', "Two LED events", &two_led_menu_},
        {'M', "Cosmic rays and muons", &muon_menu_},
        {'B', "Burst pulse mode", &burst_menu_}}),
    configuration_menu_(*this)
{
    timer_interval_us_ = 1000000; // 1Hz
    add_saved_state_supplier(&configuration_menu_);
    add_saved_state_supplier(&charge_test_menu_);
    add_saved_state_supplier(&dc_calibration_menu_);
    add_saved_state_supplier(&dc_level_menu_);
    add_saved_state_supplier(&dc_ramp_menu_);
    add_saved_state_supplier(&single_led_menu_);
    add_saved_state_supplier(&two_led_menu_);
    add_saved_state_supplier(&muon_menu_);
    add_saved_state_supplier(&burst_menu_);
    load_state(); // Menus keep their default values if there is nothing to load
}
    
MainMenu::~MainMenu()
{
    // nothing to see here
}

bool MainMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    switch(key) {
    case 'C': // Upper case only, so that it must be deliberate
        board_test_menu_.event_loop();
        this->redraw();
        break;
    case 'D':
    case 'd':
        dc_star_menu_.event_loop();
        this->redraw();
        break;
    case 'P':
    case 'p':
        pulsed_menu_.event_loop();
        this->redraw();
        break;
    case 'S': // Upper case only, as for the test menus
        configuration_menu_.event_loop();
        this->redraw();
        break;
    case 'I':
    case 'i':
        {
            board::reset();
            PopupMenu popup("Board reinitialised", 2, true, this, "Reinitialise");
            popup.event_loop();
            this->redraw();
        }
        break;
    case 23: /* ctrl-w */
        save_state_with_popup(*this, this);
        break;
    case 11: /* ctrl-K : secret keypress menu */
        {
            KeypressMenu menu;
            menu.event_loop();
            this->redraw();
        }
        break;
    case 7: /* ctrl-g : secret display of menu parameters - to remove */
        cls();
        curpos(1,1);
        WRITEVAL(req_h_);
        WRITEVAL(req_w_);
        WRITEVAL(req_pos_);
        WRITEVAL(screen_h_);
        WRITEVAL(screen_w_);
        WRITEVAL(frame_h_);
        WRITEVAL(frame_w_);
        WRITEVAL(frame_r_);
        WRITEVAL(frame_c_);
        WRITEVAL(item_count_);
        WRITEVAL(item_h_);
        WRITEVAL(item_w_);
        WRITEVAL(val_w_);
        WRITEVAL(item_r_);
        WRITEVAL(item_c_);
        WRITEVAL(val_c_);
        WRITEVAL(item_dr_);
        puts("Press ctrl-L to redraw menu...");
        break;

    default:
        if(key_count==1) {
            beep();
        }
    }
    return true;
}

void MainMenu::prepare_for_flash_write()
{
    // Events are always stopped by this point, as they stop on leaving their menu.
    // Make sure that no LED is charging or lit while the CPU is stalled
    board::outputs_off();
}

bool MainMenu::is_core1_running()
{
    return EventDispatcher::instance().is_core1_running();
}

bool MainMenu::process_timer(bool controller_is_connected, int& return_code, absolute_time_t& next_timer)
{
    if(controller_is_connected) {
        set_heartbeat(!heartbeat_);
    }
    return true;
}
