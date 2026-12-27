#pragma once

#include "menu.hpp"
#include "saved_state.hpp"

// Save the state to flash and show the result over the given menu, for use when the
// user presses Ctrl-w
void save_state_with_popup(SavedStateManager& saved_state_manager, Menu* base_menu);
