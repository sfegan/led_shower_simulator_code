#include "board.hpp"
#include "build_date.hpp"
#include "menu.hpp"
#include "pixel_keys.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Find first fitted pixel starting at the position given and moving in the
    // given direction. Returns false, changing nothing, if there isn't one.
    bool find_pixel(int& row, int& col, int start_row, int start_col, int drow, int dcol)
    {
        for(int r=start_row, c=start_col; r>=0 and r<board::NUM_ROWS
                and c>=0 and c<board::NUM_COLS; r+=drow, c+=dcol) {
            if(board::is_pixel_fitted(r, c)) {
                row = r;
                col = c;
                return true;
            }
        }
        return false;
    }
}

std::string pixel_name(int row, int col)
{
    return std::string(1, char('A' + row)) + std::to_string(col + 1);
}

bool process_pixel_keys(int& row, int& col, int key, int key_count)
{
    bool found = false;
    switch(key) {
    case Menu::KEY_UP:
        found = find_pixel(row, col, row-1, col, -1, 0);
        break;
    case Menu::KEY_DOWN:
        found = find_pixel(row, col, row+1, col, 1, 0);
        break;
    case Menu::KEY_LEFT:
        found = find_pixel(row, col, row, col-1, 0, -1);
        break;
    case Menu::KEY_RIGHT:
        found = find_pixel(row, col, row, col+1, 0, 1);
        break;
    case Menu::KEY_PAGE_UP:
        found = find_pixel(row, col, 0, col, 1, 0);
        break;
    case Menu::KEY_PAGE_DOWN:
        found = find_pixel(row, col, board::NUM_ROWS-1, col, -1, 0);
        break;
    case Menu::KEY_HOME:
        found = find_pixel(row, col, row, 0, 0, 1);
        break;
    case Menu::KEY_END:
        found = find_pixel(row, col, row, board::NUM_COLS-1, 0, -1);
        break;
    default:
        return false;
    }
    if(not found and key_count == 1) {
        Menu::beep();
    }
    return true;
}
