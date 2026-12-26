#pragma once

#include <cstdint>
#include <cstdio>

// Simple model of the flasher board, driven by the state of the GPIO pins. It
// writes a log of what the board would do. Changes are instantaneous and ideal:
// there are no settling times, diode voltage drops or leakage.
class BoardModel {
public:
    BoardModel();
    void set_log(FILE* log) { log_ = log; }
    void update(uint32_t gpio, double time); // Time in seconds

private:
    struct Pixel {
        double voltage = 0;      // On the storage capacitor
        int delay = -1;          // Value in the delay line, -1 if never programmed
        int shift_register = 0;
        bool shifted = false;    // Clocked since it was enabled
        bool enable = false;
        bool clock = false;
    };

    void update_delay_lines(uint32_t gpio);
    void update_dacs(uint32_t gpio);
    void update_pixels(uint32_t gpio);
    double vdist() const;
    void log(const char* format, ...);

    FILE* log_ = nullptr;
    double time_ = 0;
    long log_second_ = -1;   // Limit amount written in each second
    int log_lines_ = 0;
    Pixel pixels_[256];
    int dac_[4];
    uint32_t gpio_ = 0;
    int lit_pixel_ = -1;
    double lit_voltage_ = 0;
    int charging_pixel_ = -1;
};
