#include <cmath>
#include <numeric>

#include "build_date.hpp"
#include "random.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr double LN2 = 0.693147180559945;
}

void RandomGenerator::set_seed(uint32_t seed)
{
    // Fill the state using the splitmix32 generator, which cannot give all zeros
    for(auto& s : state_) {
        seed += 0x9E3779B9;
        uint32_t z = seed;
        z = (z ^ (z >> 16))*0x85EBCA6B;
        z = (z ^ (z >> 13))*0xC2B2AE35;
        s = z ^ (z >> 16);
    }
}

ExponentialDistribution::ExponentialDistribution()
{
    // Table of -log(m) for m from 1/2 to 1
    for(unsigned i=0; i<table_.size(); ++i) {
        double m = 0.5 + 0.5*i/(table_.size() - 1);
        table_[i] = std::lround(-std::log(m)*(1 << FRACTION_BITS));
    }
}

uint32_t ExponentialDistribution::next(RandomGenerator& rng) const
{
    // Write uniform random number as u = m x 2^-k, with m from 1/2 to 1. Then k has
    // the distribution of the number of leading zeros in a random word, m is
    // uniform, and -log(u) = k log(2) - log(m)
    constexpr uint32_t FIXED_LN2 = LN2*(1 << FRACTION_BITS) + 0.5;
    uint32_t x = rng.next();
    uint32_t k = (x == 0) ? 31 : __builtin_clz(x);

    // Linear interpolation in table, which is accurate to better than 1e-6
    uint32_t y = rng.next();
    uint32_t i = y >> (32 - INDEX_BITS);
    uint32_t fraction = (y >> (32 - INDEX_BITS - 12)) & 0xFFF;
    uint32_t difference = table_[i] - table_[i+1]; // Less than 2^19, as table decreases
    return k*FIXED_LN2 + table_[i] - ((difference*fraction) >> 12);
}

ByteDistribution::ByteDistribution()
{
    set_uniform(0, 255);
}

void ByteDistribution::set_uniform(int min, int max)
{
    std::vector<float> weights(256, 0.0f);
    for(int i=min; i<=max; ++i) {
        weights[i] = 1;
    }
    set_weights(weights);
}

void ByteDistribution::set_weights(const std::vector<float>& weights)
{
    // Working space is on the heap as the stack is only 2kB
    double sum = std::accumulate(weights.begin(), weights.end(), 0.0);
    std::vector<double> p(256);
    std::vector<uint8_t> small(256), large(256);
    int nsmall = 0;
    int nlarge = 0;
    for(int i=0; i<256; ++i) {
        p[i] = weights[i]*256/sum;
        if(p[i] < 1) { small[nsmall++] = i; } else { large[nlarge++] = i; }
    }
    while(nsmall and nlarge) {
        // Fill what remains of a small bin from a large one
        int s = small[--nsmall];
        int l = large[nlarge-1];
        threshold_[s] = std::lround(p[s]*65536);
        alias_[s] = l;
        p[l] -= 1 - p[s];
        if(p[l] < 1) {
            --nlarge;
            small[nsmall++] = l;
        }
    }
    // The remainder are full, other than for rounding errors
    while(nlarge) { int i = large[--nlarge]; threshold_[i] = 65536; alias_[i] = i; }
    while(nsmall) { int i = small[--nsmall]; threshold_[i] = 65536; alias_[i] = i; }
}
