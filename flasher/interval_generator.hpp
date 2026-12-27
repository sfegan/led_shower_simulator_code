#pragma once

#include <cstdint>

#include "random.hpp"

// Generate the time between events, either periodic or Poisson
class IntervalGenerator {
public:
    // The minimum interval is that needed by the board, in clock cycles
    void configure(bool poisson, double frequency, uint32_t clock_hz, uint64_t min_interval);

    uint64_t next(RandomGenerator& rng) {
        if(poisson_) {
            // Dead time followed by exponential, with mean equal to period requested
            return min_interval_ + ((mean_random_interval_*exponential_.next(rng))
                >> ExponentialDistribution::FRACTION_BITS);
        }
        // Carry over fraction of clock cycle so that average is correct
        uint64_t interval = period_ + period_remainder_;
        period_remainder_ = interval & 0xFFFF;
        return interval >> 16;
    }

private:
    ExponentialDistribution exponential_;
    bool poisson_ = false;
    uint64_t min_interval_ = 0;
    uint64_t mean_random_interval_ = 0;  // In addition to minimum
    uint64_t period_ = 0;                // Fixed point with 16 bits after the point
    uint32_t period_remainder_ = 0;
};
