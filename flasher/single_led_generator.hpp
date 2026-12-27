#pragma once

#include <vector>

#include "board.hpp"
#include "event.hpp"
#include "event_modes.hpp"
#include "interval_generator.hpp"
#include "random.hpp"

struct SingleLEDSettings {
    PixelMode pixel_mode = PixelMode::FIXED;
    board::Pixel pixel = { 0, 0 };  // If fixed
    bool random_intensity = false;
    int intensity = 128;            // If not random
    int min_intensity = 0;          // If random
    int max_intensity = 255;
};

// Events with one pixel each
class SingleLEDGenerator: public EventGenerator {
public:
    void configure(const SingleLEDSettings& settings, uint32_t seed);
    IntervalGenerator& intervals() { return intervals_; }

    void generate(Event& event) final;
    unsigned max_flashes() const final { return 1; }

private:
    SingleLEDSettings settings_;
    RandomGenerator rng_;
    IntervalGenerator intervals_;
    ByteDistribution intensity_distribution_;
    std::vector<board::Pixel> pixels_;
    unsigned next_pixel_ = 0;       // In sequence
};
