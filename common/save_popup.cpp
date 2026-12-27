#include <string>

#include "build_date.hpp"
#include "popup_menu.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

void save_state_with_popup(SavedStateManager& saved_state_manager, Menu* base_menu)
{
    bool saved = saved_state_manager.save_state();
    PopupMenu popup(saved ? std::string("Settings saved to flash")
        : std::string("Save FAILED: ") + saved_state_manager.last_error(), saved ? 2 : 0,
        true, base_menu, "Save settings");
    popup.event_loop();
    base_menu->redraw();
}
