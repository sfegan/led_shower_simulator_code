#pragma once

#include <vector>

#include "board.hpp"
#include "event.hpp"
#include "event_sequence.hpp"
#include "random.hpp"

struct MuonSettings {
    float cosmic_rate = 100;            // Hz, zero for none
    float muon_rate = 1;                // Hz, zero for none
    int diameter = 7;                   // Pixels, odd, from 3 to 13
    bool random_center = true;
    board::Pixel center = { 7, 7 };     // If not random
    int intensity = 255;                // Of muons, MAIN DAC
    bool gradient = false;              // From zero to the above, along a random axis
};

// Mixture of "cosmic rays", each a random pixel with random intensity, and "muons",
// which are rings of pixels. Each type occurs at random with its own rate.
class MuonGenerator: public EventGenerator {
public:
    struct Offset {
        int row;
        int col;
    };

    // Ring with even thickness of one pixel, relative to its center
    static std::vector<Offset> ring(int diameter);

    // Pixels of the ring that are on the board and fitted
    static int num_fitted(const std::vector<Offset>& ring, const board::Pixel& center);

    // Time that the board needs for each type of event, in seconds
    static double cosmic_time(uint32_t clock_hz);
    static double muon_time(const MuonSettings& settings, uint32_t clock_hz);

    // Cosmic rays have intensity from zero to that given
    void configure(const MuonSettings& settings, int max_cosmic_intensity,
        uint32_t clock_hz, uint32_t seed);

    void generate(Event& event) final;
    unsigned max_flashes() const final { return MAX_RING_PIXELS; }

    static constexpr unsigned MAX_RING_PIXELS = 32;

private:
    void generate_cosmic(Event& event);
    void generate_muon(Event& event);

    struct RingPixel {
        Offset offset;
        float x;            // Unit vector from center
        float y;
    };

    MuonSettings settings_;
    RandomGenerator rng_;
    ExponentialDistribution exponential_;
    ByteDistribution cosmic_intensity_;
    std::vector<board::Pixel> pixels_;
    std::vector<board::Pixel> centers_;     // Those with at least one pixel in the ring
    std::vector<RingPixel> ring_;

    uint64_t muon_threshold_ = 0;           // Probability of being a muon x 2^32
    uint64_t min_cosmic_interval_ = 0;      // Clock cycles
    uint64_t min_muon_interval_ = 0;
    uint64_t mean_random_interval_ = 0;     // In addition to minimum
};
