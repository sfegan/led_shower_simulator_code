#pragma once

#include <string>

// Name of pixel shown to the user: rows are A to P and columns are 1 to 16. Rows
// and columns are numbered from 0 everywhere else in the code.
std::string pixel_name(int row, int col);

// Move between pixels using the cursor, Home, End, Page Up and Page Down keys,
// skipping those that are not fitted on this version of the board. Returns true
// if the key was one of these.
bool process_pixel_keys(int& row, int& col, int key, int key_count);
