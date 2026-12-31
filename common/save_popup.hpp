#pragma once

#include <string>

#include "menu.hpp"
#include "saved_state.hpp"

// Save the state of one menu to flash and show the result over it, for use when the
// user presses Ctrl-w. Those of other menus are not changed. Must not be called while
// anything is lit or pulsed, as the program stops while writing. Returns true if saved.
bool save_state_with_popup(SavedStateSupplierConsumer& supplier, Menu* base_menu,
    const std::string& description = "Settings of this menu");
