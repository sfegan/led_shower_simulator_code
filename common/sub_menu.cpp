#include <cctype>

#include "build_date.hpp"
#include "sub_menu.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

SubMenu::SubMenu(const std::string& title, const std::vector<Entry>& entries):
    SimpleItemValueMenu(make_menu_items(entries), title), entries_(entries)
{
    timer_interval_us_ = 1000000; // 1Hz
}

SubMenu::~SubMenu()
{
    // nothing to see here
}

std::vector<SimpleItemValueMenu::MenuItem> SubMenu::make_menu_items(
    const std::vector<Entry>& entries)
{
    std::vector<MenuItem> menu_items;
    for(const auto& entry : entries) {
        menu_items.emplace_back(std::string(1, entry.key) + "       : " + entry.description, 0);
    }
    if(entries.empty()) {
        menu_items.emplace_back("Nothing here yet", 0);
    }
    menu_items.emplace_back("q       : Exit menu", 0);
    return menu_items;
}

bool SubMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters,
    absolute_time_t& next_timer)
{
    int lower_key = (key >= 'A' and key <= 'Z') ? std::tolower(key) : key;
    for(const auto& entry : entries_) {
        if(key == entry.key or lower_key == entry.key) {
            entry.menu->event_loop();
            this->redraw();
            return true;
        }
    }
    if(lower_key == 'q') {
        return_code = 0;
        return false;
    }
    if(key_count == 1) {
        beep();
    }
    return true;
}

bool SubMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    if(controller_is_connected) {
        set_heartbeat(!heartbeat_);
    }
    return true;
}
