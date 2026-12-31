#include <string>

#include "build_date.hpp"
#include "popup_menu.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

bool save_state_with_popup(SavedStateSupplierConsumer& supplier, Menu* base_menu,
    const std::string& description)
{
    const char* error = "";
    bool saved = supplier.save_this_state(error);
    PopupMenu popup(saved ? description + " saved to flash"
        : std::string("Save FAILED: ") + error, saved ? 2 : 0, true, base_menu, "Save");
    popup.event_loop();
    base_menu->redraw();
    return saved;
}
