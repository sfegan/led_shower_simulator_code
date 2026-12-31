#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "board.hpp"

// Calibration coefficients of each pixel. To add another: add it to this list, before
// the last, and to the descriptions in calibration_table.cpp.
enum class Coefficient {
    DELAY_OFFSET,
    NUM_COEFFICIENTS // MUST BE LAST ITEM IN LIST
};

struct CoefficientInfo {
    const char* table_name;     // In first line of file
    const char* units;
    float min;
    float max;
};

const CoefficientInfo& coefficient_info(Coefficient coefficient);

// Values are stored as integers, in thousandths of the units of the coefficient, so that
// they do not change when they are written to a file and read back
class CalibrationTable {
public:
    static constexpr int NUM_PIXELS = board::NUM_ROWS*board::NUM_COLS;
    using Values = std::array<int32_t, NUM_PIXELS>; // In order of cell number

    static int pixel_index(int row, int col) { return row*board::NUM_COLS + col; }
    static bool is_valid(Coefficient coefficient, int32_t value);
    static int32_t to_stored(float value);
    static std::string format(int32_t value);       // e.g. "-0.750"

    Values& values(Coefficient coefficient) { return values_[int(coefficient)]; }
    const Values& values(Coefficient coefficient) const { return values_[int(coefficient)]; }

    // Lines of a file with one coefficient of all pixels, that can be read by the class
    // below
    std::vector<std::string> file_lines(Coefficient coefficient) const;

    std::vector<int32_t> get_saved_state() const;
    bool set_saved_state(const std::vector<int32_t>& state);

private:
    std::array<Values, size_t(Coefficient::NUM_COEFFICIENTS)> values_ = {};
};

// Reads a file such as this, with one coefficient for some or all of the pixels:
//
//   $ delay_calib_table
//   # Comment
//   A1  0.750
//   A2 -0.500
//   end 2 $
//
// The number at the end is that of the pixels. If anything is wrong then the whole file is
// refused, but it must still be read up to the end.
class CalibrationFileReader {
public:
    // Characters between the two '$', which are not included
    void add(char c);

    // To be called at the second '$'. Returns whether the file is good.
    bool finish();

    int line_number() const { return line_number_; }
    const std::string& error() const { return error_; }

    // Only if the file is good
    Coefficient coefficient() const { return coefficient_; }
    int num_pixels() const { return num_pixels_; }
    int32_t min_value() const;
    int32_t max_value() const;
    void copy_to(CalibrationTable& table) const; // Other pixels are not changed

private:
    void end_line();
    void process_line();
    void fail(const std::string& error);

    static constexpr size_t MAX_LINE_LENGTH = 100;

    std::string line_;
    int line_number_ = 1;
    bool last_was_cr_ = false;
    bool have_name_ = false;
    bool have_end_ = false;
    std::string error_;
    Coefficient coefficient_ = Coefficient::DELAY_OFFSET;
    int num_pixels_ = 0;
    std::array<bool, CalibrationTable::NUM_PIXELS> have_pixel_ = {};
    CalibrationTable::Values values_ = {};
};
