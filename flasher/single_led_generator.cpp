#include "build_date.hpp"
#include "single_led_generator.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);
}

void SingleLEDGenerator::configure(const SingleLEDSettings& settings, uint32_t seed)
{
    settings_ = settings;
    rng_.set_seed(seed);
    pixels_ = board::fitted_pixels();
    next_pixel_ = 0;
    intensity_distribution_.set_uniform(settings.min_intensity, settings.max_intensity);
}

void SingleLEDGenerator::generate(Event& event)
{
    event.interval = intervals_.next(rng_);

    board::Pixel pixel = settings_.pixel;
    if(settings_.pixel_mode == PixelMode::RANDOM) {
        pixel = pixels_[rng_.next_below(pixels_.size())];
    } else if(settings_.pixel_mode == PixelMode::SEQUENCE) {
        pixel = pixels_[next_pixel_];
        if(++next_pixel_ == pixels_.size()) {
            next_pixel_ = 0;
        }
    }

    PixelFlash flash;
    flash.row = pixel.row;
    flash.col = pixel.col;
    flash.intensity = settings_.random_intensity ?
        intensity_distribution_.next(rng_) : settings_.intensity;
    flash.delay = 0;

    event.flashes.clear();
    event.flashes.push_back(flash);
}
