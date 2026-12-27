#pragma once

#include <vector>

#include "board.hpp"
#include "event.hpp"
#include "event_modes.hpp"
#include "event_sequence.hpp"
#include "interval_generator.hpp"
#include "random.hpp"

struct TwoLEDSettings {
    struct LED {
        PixelMode pixel_mode = PixelMode::FIXED;
        board::Pixel pixel = { 0, 0 };  // If fixed
        IntensityMode intensity_mode = IntensityMode::FIXED;
        int intensity = 128;            // If fixed
    };

    LED leds[2];
    int min_intensity = 0;              // If random, for both LEDs
    int max_intensity = 255;
    bool random_delay = false;          // Of second pixel after first
    int delay = 0;                      // If fixed, in steps of the delay line
    int min_delay = 0;                  // If random
    int max_delay = 255;
};

// Events with two different pixels, the second of which can be delayed. The delay
// line of the first is always set to zero.
class TwoLEDGenerator: public EventGenerator {
public:
    void configure(const TwoLEDSettings& settings, uint32_t seed);
    IntervalGenerator& intervals() { return intervals_; }

    void generate(Event& event) final;
    unsigned max_flashes() const final { return 2; }
    uint8_t initial_delay() const final { return initial_delay(settings_); }

    static uint8_t initial_delay(const TwoLEDSettings& settings);
    static EventCost event_cost(const TwoLEDSettings& settings);

    // Pixels that are fitted next to given pixel, including diagonally
    static std::vector<board::Pixel> find_neighbors(const board::Pixel& pixel);

private:
    // Pixels are given by their index in the list of those fitted
    unsigned random_pixel_except(unsigned pixel) {
        unsigned i = rng_.next_below(pixels_.size() - 1);
        return i < pixel ? i : i + 1;
    }
    unsigned next_in_sequence(unsigned pixel) const {
        return pixel + 1 == pixels_.size() ? 0 : pixel + 1;
    }
    void choose_pixels(unsigned& first, unsigned& second);
    uint8_t choose_intensity(int iled);

    TwoLEDSettings settings_;
    RandomGenerator rng_;
    IntervalGenerator intervals_;
    ByteDistribution intensity_distribution_;
    ByteDistribution delay_distribution_;

    std::vector<board::Pixel> pixels_;
    std::vector<uint8_t> first_pixels_;          // Those allowed for the first pixel
    std::vector<uint8_t> neighbors_;             // For all pixels, one after another
    std::vector<uint16_t> neighbors_start_;      // Start for each pixel, and end of last
    unsigned fixed_[2] = { 0, 0 };
    unsigned next_first_ = 0;                    // Index in first_pixels_
    unsigned next_second_ = 0;
};
