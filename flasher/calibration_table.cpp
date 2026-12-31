#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "build_date.hpp"
#include "calibration_table.hpp"
#include "input_menu.hpp"
#include "pixel_keys.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr int NUM_COEFFICIENTS = int(Coefficient::NUM_COEFFICIENTS);

    const CoefficientInfo COEFFICIENT_INFO[NUM_COEFFICIENTS] = {
        {"delay_calib_table", "ns", -20.0f, 20.0f}
    };

    // Split at spaces, tabs and commas, and stop at a comment
    std::vector<std::string> split(const std::string& line)
    {
        std::vector<std::string> words;
        bool in_word = false;
        for(char c : line) {
            if(c == '#') {
                break;
            }
            if(c == ' ' or c == '\t' or c == ',') {
                in_word = false;
                continue;
            }
            if(not in_word) {
                words.emplace_back();
                in_word = true;
            }
            words.back().push_back(c);
        }
        return words;
    }

    bool parse_natural(const std::string& s, int& value)
    {
        return not s.empty() and std::isdigit((unsigned char)s[0])
            and InplaceInputMenu::parse_value(s, value);
    }

    bool parse_pixel(const std::string& s, int& index)
    {
        int col;
        if(s.empty() or not parse_natural(s.substr(1), col)) {
            return false;
        }
        int row = std::toupper((unsigned char)s[0]) - 'A';
        if(row < 0 or row >= board::NUM_ROWS or col < 1 or col > board::NUM_COLS) {
            return false;
        }
        index = CalibrationTable::pixel_index(row, col-1);
        return true;
    }

    // Something from the file to include in a message
    std::string quoted(const std::string& s)
    {
        std::string printable;
        for(char c : s.substr(0, 20)) {
            printable.push_back(c >= ' ' and c <= '~' ? c : '?');
        }
        return "\"" + printable + "\"";
    }
}

const CoefficientInfo& coefficient_info(Coefficient coefficient)
{
    return COEFFICIENT_INFO[int(coefficient)];
}

bool CalibrationTable::is_valid(Coefficient coefficient, int32_t value)
{
    const auto& info = coefficient_info(coefficient);
    return value >= to_stored(info.min) and value <= to_stored(info.max);
}

int32_t CalibrationTable::to_stored(float value)
{
    return std::lround(value*1000.0);
}

std::string CalibrationTable::format(int32_t value)
{
    const int magnitude = std::abs(int(value));
    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%s%d.%03d", value < 0 ? "-" : "",
        magnitude/1000, magnitude%1000);
    return buffer;
}

std::vector<std::string> CalibrationTable::file_lines(Coefficient coefficient) const
{
    const auto& info = coefficient_info(coefficient);
    std::vector<std::string> lines;
    lines.push_back(std::string("$ ") + info.table_name);
    lines.push_back(std::string("# Pixel and value (") + info.units + ")");
    for(int index=0; index<NUM_PIXELS; ++index) {
        std::string name = pixel_name(index/board::NUM_COLS, index%board::NUM_COLS);
        std::string value = format(values(coefficient)[index]);
        name.resize(4, ' ');
        lines.push_back(name + std::string(value.size() < 8 ? 8-value.size() : 0, ' ') + value);
    }
    lines.push_back("end " + std::to_string(NUM_PIXELS) + " $");
    return lines;
}

std::vector<int32_t> CalibrationTable::get_saved_state() const
{
    std::vector<int32_t> state;
    for(const auto& values : values_) {
        state.insert(state.end(), values.begin(), values.end());
    }
    return state;
}

bool CalibrationTable::set_saved_state(const std::vector<int32_t>& state)
{
    // There are fewer values if saved before the last coefficients were added
    if(state.empty() or state.size()%NUM_PIXELS != 0
            or state.size() > size_t(NUM_COEFFICIENTS*NUM_PIXELS)) {
        return false;
    }
    for(size_t i=0; i<state.size(); ++i) {
        if(not is_valid(Coefficient(i/NUM_PIXELS), state[i])) {
            return false;
        }
    }
    for(size_t i=0; i<state.size(); ++i) {
        values_[i/NUM_PIXELS][i%NUM_PIXELS] = state[i];
    }
    return true;
}

void CalibrationFileReader::add(char c)
{
    // Lines can end with any of "\n", "\r" and "\r\n". Terminals usually send "\r".
    if(c == '\r' or (c == '\n' and not last_was_cr_)) {
        end_line();
        ++line_number_;
    } else if(c != '\n') {
        if(line_.size() < MAX_LINE_LENGTH) {
            line_.push_back(c);
        } else {
            fail("line is too long");
        }
    }
    last_was_cr_ = c == '\r';
}

void CalibrationFileReader::end_line()
{
    if(error_.empty()) {
        process_line();
    }
    line_.clear();
}

void CalibrationFileReader::fail(const std::string& error)
{
    // Those that follow are often caused by the first
    if(error_.empty()) {
        error_ = "Line " + std::to_string(line_number_) + ": " + error;
    }
}

void CalibrationFileReader::process_line()
{
    const auto words = split(line_);
    if(not have_name_) {
        // This must be on the same line as the '$'
        if(words.size() != 1) {
            return fail("must be $ and name of table");
        }
        for(int i=0; i<NUM_COEFFICIENTS; ++i) {
            if(words[0] == COEFFICIENT_INFO[i].table_name) {
                coefficient_ = Coefficient(i);
                have_name_ = true;
                return;
            }
        }
        return fail("unknown table " + quoted(words[0]));
    }

    if(words.empty()) {
        return;
    }
    if(have_end_) {
        return fail("nothing can follow the end");
    }
    if(words[0] == "end") {
        int n;
        if(words.size() != 2 or not parse_natural(words[1], n)) {
            return fail("must be end and number of pixels");
        }
        if(n != num_pixels_) {
            return fail("end says " + std::to_string(n) + " pixels, but there are "
                + std::to_string(num_pixels_));
        }
        if(n == 0) {
            return fail("there are no pixels");
        }
        have_end_ = true;
        return;
    }

    int index;
    float value;
    if(words.size() != 2) {
        return fail("must be a pixel and its value");
    }
    if(not parse_pixel(words[0], index)) {
        return fail("unknown pixel " + quoted(words[0]));
    }
    if(have_pixel_[index]) {
        return fail("pixel " + quoted(words[0]) + " is there twice");
    }
    if(not InplaceInputMenu::parse_value(words[1], value)) {
        return fail(quoted(words[1]) + " is not a number");
    }
    // Check before conversion, as it might not fit in an integer
    const auto& info = coefficient_info(coefficient_);
    if(value < info.min or value > info.max) {
        return fail(quoted(words[1]) + " is not between " + std::to_string(int(info.min))
            + " and " + std::to_string(int(info.max)) + " " + info.units);
    }
    values_[index] = CalibrationTable::to_stored(value);
    have_pixel_[index] = true;
    ++num_pixels_;
}

bool CalibrationFileReader::finish()
{
    end_line();
    if(not have_end_) {
        fail("incomplete, as there is no end line");
    }
    return error_.empty();
}

int32_t CalibrationFileReader::min_value() const
{
    int32_t result = INT32_MAX;
    for(int i=0; i<CalibrationTable::NUM_PIXELS; ++i) {
        if(have_pixel_[i]) {
            result = std::min(result, values_[i]);
        }
    }
    return result;
}

int32_t CalibrationFileReader::max_value() const
{
    int32_t result = INT32_MIN;
    for(int i=0; i<CalibrationTable::NUM_PIXELS; ++i) {
        if(have_pixel_[i]) {
            result = std::max(result, values_[i]);
        }
    }
    return result;
}

void CalibrationFileReader::copy_to(CalibrationTable& table) const
{
    for(int i=0; i<CalibrationTable::NUM_PIXELS; ++i) {
        if(have_pixel_[i]) {
            table.values(coefficient_)[i] = values_[i];
        }
    }
}
