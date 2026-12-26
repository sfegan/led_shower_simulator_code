#pragma once

#include <string>
#include <vector>

#include "menu.hpp"

// Menu whose only purpose is to open other menus
class SubMenu: public SimpleItemValueMenu {
public:
    struct Entry {
        char key;                // If lower case then upper case works also
        std::string description;
        Menu* menu;              // Not owned by this menu
    };

    SubMenu(const std::string& title, const std::vector<Entry>& entries);
    virtual ~SubMenu();
    bool process_key_press(int key, int key_count, int& return_code,
        const std::vector<std::string>& escape_sequence_parameters,
        absolute_time_t& next_timer) final;
    bool process_timer(bool controller_is_connected, int& return_code,
        absolute_time_t& next_timer) final;

private:
    static std::vector<MenuItem> make_menu_items(const std::vector<Entry>& entries);

    std::vector<Entry> entries_;
};
