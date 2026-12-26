#include <algorithm>

#include "build_date.hpp"
#include "single_led_generator.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

void SingleLEDGenerator::configure(const SingleLEDSettings& settings, uint32_t clock_hz,
    uint64_t min_interval, uint32_t seed)
{
    settings_ = settings;
    rng_.set_seed(seed);
    pixels_ = board::fitted_pixels();
    intensity_distribution_.set_uniform(settings.min_intensity, settings.max_intensity);

    double period = std::max(double(clock_hz)/settings.frequency, double(min_interval));
    min_interval_ = min_interval;
    mean_random_interval_ = period - min_interval;
    period_ = period*65536;
    period_remainder_ = 0;
}

void SingleLEDGenerator::generate(Event& event)
{
    if(settings_.poisson) {
        // Dead time followed by exponential, with mean equal to period requested
        event.interval = min_interval_ + ((mean_random_interval_*exponential_.next(rng_))
            >> ExponentialDistribution::FRACTION_BITS);
    } else {
        // Carry over fraction of clock cycle so that average is correct
        uint64_t interval = period_ + period_remainder_;
        event.interval = interval >> 16;
        period_remainder_ = interval & 0xFFFF;
    }

    PixelFlash flash;
    if(settings_.random_pixel) {
        const auto& pixel = pixels_[rng_.next_below(pixels_.size())];
        flash.row = pixel.row;
        flash.col = pixel.col;
    } else {
        flash.row = settings_.row;
        flash.col = settings_.col;
    }
    flash.intensity = settings_.random_intensity ?
        intensity_distribution_.next(rng_) : settings_.intensity;
    flash.delay = 0;

    event.flashes.clear();
    event.flashes.push_back(flash);
}
