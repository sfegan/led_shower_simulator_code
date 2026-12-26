#pragma once

#include <array>
#include <cstdint>
#include <vector>

// Fast random number generator: xoshiro128++ by D. Blackman and S. Vigna
class RandomGenerator {
public:
    explicit RandomGenerator(uint32_t seed = 1) { set_seed(seed); }
    void set_seed(uint32_t seed);

    uint32_t next() {
        uint32_t result = rotate(state_[0] + state_[3], 7) + state_[0];
        uint32_t t = state_[1] << 9;
        state_[2] ^= state_[0];
        state_[3] ^= state_[1];
        state_[1] ^= state_[2];
        state_[0] ^= state_[3];
        state_[2] ^= t;
        state_[3] = rotate(state_[3], 11);
        return result;
    }

    // Integer from 0 to n-1
    uint32_t next_below(uint32_t n) { return (uint64_t(next())*n) >> 32; }

private:
    static uint32_t rotate(uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }
    uint32_t state_[4];
};

// Exponentially distributed numbers with mean of one, as needed for the intervals
// of a Poisson process, without calculating any logarithms
class ExponentialDistribution {
public:
    static constexpr int FRACTION_BITS = 27;

    ExponentialDistribution();

    // Fixed point number with FRACTION_BITS bits after the point, at most 22.2
    uint32_t next(RandomGenerator& rng) const;

private:
    static constexpr int INDEX_BITS = 9;
    std::array<uint32_t, (1<<INDEX_BITS) + 1> table_;
};

// Integers from 0 to 255 with any distribution, in a time that does not depend on
// the distribution (Walker's alias method)
class ByteDistribution {
public:
    ByteDistribution();
    void set_weights(const std::vector<float>& weights); // 256 values, any normalisation
    void set_uniform(int min, int max);

    int next(RandomGenerator& rng) const {
        uint32_t x = rng.next();
        int i = x >> 24;
        return ((x >> 8) & 0xFFFF) < threshold_[i] ? i : alias_[i];
    }

private:
    std::array<uint32_t, 256> threshold_; // Probability to use index itself, x 65536
    std::array<uint8_t, 256> alias_;
};
