#include "board.hpp"
#include "build_date.hpp"
#include "configuration_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

ConfigurationMenu::ConfigurationMenu():
    SimpleItemValueMenu(make_menu_items(), "Configuration")
{
    timer_interval_us_ = 1000000; // 1Hz
    set_board_version_value(false);
}

std::vector<SimpleItemValueMenu::MenuItem> ConfigurationMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_BOARD_VERSION) = {"v       : Change board version", 18, ""};
    menu_items.at(MIP_EXIT)          = {"q       : Exit menu", 0, ""};
    menu_items.at(MIP_NOTE)          = {"Use Ctrl-w in the main menu to save the configuration", 0, ""};
    return menu_items;
}

void ConfigurationMenu::set_board_version_value(bool draw)
{
    menu_items_[MIP_BOARD_VERSION].set_value(
        board::version() == board::Version::PROTOTYPE_64 ? "64 LED (Prototype)" : "256 LED");
    if(draw)draw_item_value(MIP_BOARD_VERSION);
}

bool ConfigurationMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    switch(key) {
    case 'v':
    case 'V':
        board::set_version(board::version() == board::Version::FULL_256
            ? board::Version::PROTOTYPE_64 : board::Version::FULL_256);
        set_board_version_value();
        break;
    case 'q':
    case 'Q':
        return_code = 0;
        return false;
    default:
        if(key_count==1) {
            beep();
        }
    }
    return true;
}

bool ConfigurationMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    if(controller_is_connected) {
        set_heartbeat(!heartbeat_);
    }
    return true;
}

std::vector<int32_t> ConfigurationMenu::get_saved_state()
{
    return { int32_t(board::version()) };
}

bool ConfigurationMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 1 or (state[0] != int32_t(board::Version::FULL_256)
            and state[0] != int32_t(board::Version::PROTOTYPE_64))) {
        return false;
    }
    board::set_version(board::Version(state[0]));
    set_board_version_value(false);
    return true;
}

int32_t ConfigurationMenu::get_version()
{
    return 0;
}

int32_t ConfigurationMenu::get_supplier_id()
{
    return 0x47464E43; // "CNFG"
}
