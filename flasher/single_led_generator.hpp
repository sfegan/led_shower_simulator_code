#pragma once

#include <vector>

#include "board.hpp"
#include "event.hpp"
#include "random.hpp"

// Values are saved in flash so should not be changed
enum class PixelMode {
    FIXED    = 0,
    RANDOM   = 1,
    SEQUENCE = 2   // All pixels that are fitted, in order of cell number, repeatedly
};

struct SingleLEDSettings {
    PixelMode pixel_mode = PixelMode::FIXED;
    int row = 0;                // If fixed
    int col = 0;
    bool random_intensity = false;
    int intensity = 128;        // If not random
    int min_intensity = 0;      // If random
    int max_intensity = 255;
    bool poisson = false;       // Otherwise periodic
    float frequency = 100;      // Hz
};

// Events with one pixel each
class SingleLEDGenerator: public EventGenerator {
public:
    // The minimum interval is that needed by the board, in clock cycles
    void configure(const SingleLEDSettings& settings, uint32_t clock_hz,
        uint64_t min_interval, uint32_t seed);

    void generate(Event& event) final;
    unsigned max_flashes() const final { return 1; }

private:
    SingleLEDSettings settings_;
    RandomGenerator rng_;
    ExponentialDistribution exponential_;
    ByteDistribution intensity_distribution_;
    std::vector<board::Pixel> pixels_;
    unsigned next_pixel_ = 0;            // In sequence

    uint64_t min_interval_ = 0;
    uint64_t mean_random_interval_ = 0;  // In addition to minimum
    uint64_t period_ = 0;                // Fixed point with 16 bits after the point
    uint32_t period_remainder_ = 0;
};
