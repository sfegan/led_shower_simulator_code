#pragma once

#include "popup_menu.hpp"

// Shown by all menus when '$' is pressed, or a file is pasted by mistake. Discards all
// keys up to and including the next '$'.
class IgnoreInputPopup: public PopupMenu {
public:
    explicit IgnoreInputPopup(Menu* base_menu);
    virtual ~IgnoreInputPopup() { }
    bool takes_all_keys() const final { return true; }
    bool process_key_press(int key, int key_count, int& return_code,
        const std::vector<std::string>& escape_sequence_parameters,
        absolute_time_t& next_timer) final;
    bool process_timer(bool controller_is_connected, int& return_code,
        absolute_time_t& next_timer) final;
private:
    Menu* base_menu_;
};
