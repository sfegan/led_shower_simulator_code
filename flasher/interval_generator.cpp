#include <algorithm>

#include "build_date.hpp"
#include "interval_generator.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

void IntervalGenerator::configure(bool poisson, double frequency, uint32_t clock_hz,
    uint64_t min_interval)
{
    double period = std::max(clock_hz/frequency, double(min_interval));
    poisson_ = poisson;
    min_interval_ = min_interval;
    mean_random_interval_ = period - min_interval;
    period_ = period*65536;
    period_remainder_ = 0;
}
