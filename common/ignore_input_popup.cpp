#include "build_date.hpp"
#include "ignore_input_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

IgnoreInputPopup::IgnoreInputPopup(Menu* base_menu):
    PopupMenu("All input is ignored until $ is pressed", 0, false, base_menu, "Input ignored"),
    base_menu_(base_menu)
{
    // nothing to see here
}

bool IgnoreInputPopup::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    return_code = 0;
    return key != IGNORE_INPUT_KEY;
}

bool IgnoreInputPopup::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    // The menu below must continue, as it may be controlling the light, but is told that
    // there is no terminal so that it does not draw over this popup. What it returns
    // does not matter, since it is not this popup that would have to finish.
    int base_return_code = 0;
    base_menu_->process_timer(false, base_return_code, next_timer);
    return true;
}
