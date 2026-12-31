#include <string>

#include <pico/stdlib.h>
#include <pico/stdio.h>

#include "board.hpp"
#include "build_date.hpp"
#include "calibration_menu.hpp"
#include "ignore_input_popup.hpp"
#include "input_menu.hpp"
#include "pixel_keys.hpp"
#include "popup_menu.hpp"
#include "save_popup.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Receives a file that is pasted into the terminal. Before the first '$' it can be
    // closed with q, Esc or Ctrl-c. After that it takes everything up to the next '$',
    // even if there is an error, so that the rest is not taken as commands.
    class UploadPopup: public FramedMenu {
    public:
        explicit UploadPopup(Menu* base_menu):
            FramedMenu("Upload data file", 7, 60, 0, 100000 /* 10Hz */), base_menu_(base_menu)
        {
            // nothing to see here
        }

        const CalibrationFileReader& reader() const { return reader_; }

        bool takes_all_keys() const final { return true; }

        void redraw() final
        {
            if(not first_redraw_) {
                base_menu_->redraw();
            }
            first_redraw_ = false;
            FramedMenu::redraw();
            draw_message();
        }

        // Returns 1 if a whole file was received, whether it is good or not
        bool process_key_press(int key, int key_count, int& return_code,
            const std::vector<std::string>& escape_sequence_parameters,
            absolute_time_t& next_timer) final
        {
            if(receiving_) {
                if(key == IGNORE_INPUT_KEY) {
                    return_code = 1;
                    return false;
                }
                reader_.add(key);
            } else if(key == IGNORE_INPUT_KEY) {
                receiving_ = true;
                draw_message();
            } else if(key == 'q' or key == 'Q' or key == 27 /* Esc */ or key == 3 /* Ctrl-c */) {
                return_code = 0;
                return false;
            }
            return true;
        }

        bool process_timer(bool controller_is_connected, int& return_code,
            absolute_time_t& next_timer) final
        {
            if(controller_is_connected and receiving_) {
                draw_message();
            }
            return true;
        }

        bool controller_disconnected(int& return_code) final
        {
            return_code = 0;
            return false;
        }

    private:
        void draw_message()
        {
            curpos(frame_r_+5, frame_c_+4);
            puts_raw_nonl(receiving_ ?
                "Receiving line " + std::to_string(reader_.line_number()) + ", until $"
                : std::string("Paste file into terminal, or press q to cancel"),
                frame_w_-6, true);
        }

        Menu* base_menu_;
        CalibrationFileReader reader_;
        bool receiving_ = false;
        bool first_redraw_ = true;
    };
}

CalibrationMenu::CalibrationMenu():
    SimpleItemValueMenu(make_menu_items(), "Pixel calibration coefficients")
{
    timer_interval_us_ = 1000000; // 1Hz
    set_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> CalibrationMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_STATUS)       = {"Coefficients of all pixels", 18, ""};
    menu_items.at(MIP_ROWCOL)       = {"Cursors : Change column & row", 3, ""};
    menu_items.at(MIP_DELAY_OFFSET) = {"d       : Zero delay offset (ns)", 7, ""};
    menu_items.at(MIP_UPLOAD)       = {"U       : Upload data file, by pasting it", 0, ""};
    menu_items.at(MIP_EXPORT)       = {"X       : Export data file, to be copied", 0, ""};
    menu_items.at(MIP_SAVE)         = {"Ctrl-w  : Save coefficients to flash", 0, ""};
    menu_items.at(MIP_EXIT)         = {"q       : Exit menu", 0, ""};
    menu_items.at(MIP_NOTE)         = {"Coefficients are not yet used by any other menu", 0, ""};
    return menu_items;
}

void CalibrationMenu::set_values(bool draw)
{
    const int index = CalibrationTable::pixel_index(row_, col_);
    menu_items_[MIP_STATUS].set_value(changed_ ? "CHANGED, not saved" : "not changed");
    menu_items_[MIP_ROWCOL].set_value(pixel_name(row_, col_));
    menu_items_[MIP_DELAY_OFFSET].set_value(
        CalibrationTable::format(table_.values(Coefficient::DELAY_OFFSET)[index]));
    if(draw) {
        for(auto item : { MIP_STATUS, MIP_ROWCOL, MIP_DELAY_OFFSET }) {
            draw_item_value(item);
        }
    }
}

void CalibrationMenu::change_coefficient(Coefficient coefficient, int iitem)
{
    const auto& info = coefficient_info(coefficient);
    int32_t& stored = table_.values(coefficient)[CalibrationTable::pixel_index(row_, col_)];
    float value = 0;
    if(InplaceInputMenu::input_value_in_range(value, info.min, info.max, this, iitem, 7)) {
        const int32_t new_value = CalibrationTable::to_stored(value);
        changed_ |= new_value != stored;
        stored = new_value;
    }
}

void CalibrationMenu::upload_file()
{
    UploadPopup upload(this);
    // All keys, including these, could be in the file
    if(upload.event_loop(/* enable_esc= */ false, /* enable_reboot= */ false) != 1) {
        this->redraw();
        return;
    }
    CalibrationFileReader reader = upload.reader();
    std::string message;
    const bool good = reader.finish();
    if(good) {
        reader.copy_to(table_);
        changed_ = true;
        set_values(false);
        message = std::to_string(reader.num_pixels()) + " pixels, from "
            + CalibrationTable::format(reader.min_value()) + " to "
            + CalibrationTable::format(reader.max_value()) + " "
            + coefficient_info(reader.coefficient()).units + ". Use Ctrl-w to save";
    } else {
        message = reader.error();
    }
    this->redraw();
    PopupMenu popup(message, 0, true, this, good ? "File accepted"
        : "File REFUSED, nothing is changed");
    popup.event_loop();
    this->redraw();
}

void CalibrationMenu::export_file(Coefficient coefficient)
{
    cls();
    curpos(1, 1);
    puts_raw_nonl("Copy from the first $ to the last, into a file\r\n\r\n");
    for(const auto& line : table_.file_lines(coefficient)) {
        puts_raw_nonl(line);
        puts_raw_nonl("\r\n");
    }
    puts_raw_nonl("\r\nPress any key to return to the menu");
    // Wait here, as any menu would draw over the file
    int key = -1;
    while(stdio_usb_connected() and key < 0) {
        key = getchar_timeout_us(100000);
    }
    this->redraw();
    if(key == IGNORE_INPUT_KEY) {
        IgnoreInputPopup popup(this);
        popup.event_loop(/* enable_esc= */ false, /* enable_reboot= */ false);
        this->redraw();
    }
}

bool CalibrationMenu::event_loop_starting(int& return_code)
{
    auto state = board::read_state();
    row_ = state.row;
    col_ = state.col;
    set_values(false);
    return true;
}

bool CalibrationMenu::process_key_press(int key, int key_count, int& return_code,
    const std::vector<std::string>& escape_sequence_parameters, absolute_time_t& next_timer)
{
    if(process_pixel_keys(row_, col_, key, key_count)) {
        board::select_pixel(row_, col_);
        set_values();
        return true;
    }

    switch(key) {
    case 'd':
    case 'D':
        change_coefficient(Coefficient::DELAY_OFFSET, MIP_DELAY_OFFSET);
        break;
    case 'u':
    case 'U':
        upload_file();
        break;
    case 'x':
    case 'X':
        export_file(Coefficient::DELAY_OFFSET);
        break;
    case 23: /* ctrl-w */
        if(save_state_with_popup(*this, this, "Calibration coefficients")) {
            changed_ = false;
        }
        break;
    case 'q':
    case 'Q':
        return_code = 0;
        return false;
    default:
        if(key_count==1) {
            beep();
        }
        return true;
    }
    set_values();
    return true;
}

bool CalibrationMenu::process_timer(bool controller_is_connected, int& return_code,
    absolute_time_t& next_timer)
{
    if(controller_is_connected) {
        set_heartbeat(!heartbeat_);
    }
    return true;
}

std::vector<int32_t> CalibrationMenu::get_saved_state()
{
    return table_.get_saved_state();
}

bool CalibrationMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(not table_.set_saved_state(state)) {
        return false;
    }
    changed_ = false;
    set_values(false);
    return true;
}

int32_t CalibrationMenu::get_version()
{
    return 0;
}

int32_t CalibrationMenu::get_supplier_id()
{
    return 0x424C4143; // "CALB"
}
