#include "build_date.hpp"
#include "two_led_generator.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    unsigned find_index(const std::vector<board::Pixel>& pixels, const board::Pixel& pixel)
    {
        for(unsigned i=0; i<pixels.size(); ++i) {
            if(pixels[i].row == pixel.row and pixels[i].col == pixel.col) {
                return i;
            }
        }
        return 0;
    }
}

std::vector<board::Pixel> TwoLEDGenerator::find_neighbors(const board::Pixel& pixel)
{
    std::vector<board::Pixel> neighbors;
    for(int row=pixel.row-1; row<=pixel.row+1; ++row) {
        for(int col=pixel.col-1; col<=pixel.col+1; ++col) {
            if((row != pixel.row or col != pixel.col) and board::is_pixel_fitted(row, col)) {
                neighbors.push_back({row, col});
            }
        }
    }
    return neighbors;
}

uint8_t TwoLEDGenerator::initial_delay(const TwoLEDSettings& settings)
{
    // If the first pixel never changes then all of the others can have the delay of
    // the second from the start, and need not be programmed again
    return (settings.leds[0].pixel_mode == PixelMode::FIXED and not settings.random_delay) ?
        settings.delay : 0;
}

EventCost TwoLEDGenerator::event_cost(const TwoLEDSettings& settings)
{
    EventCost cost;
    cost.num_flashes = 2;

    const auto& first = settings.leds[0];
    const auto& second = settings.leds[1];
    bool same = second.intensity_mode == IntensityMode::SAME;
    if(first.intensity_mode == IntensityMode::FIXED
            and (same or second.intensity_mode == IntensityMode::FIXED)) {
        // If different then the DAC changes only once for each event, as the order in
        // which the pixels are charged alternates
        cost.dac_between = (same or first.intensity == second.intensity) ? 0 : 1;
    } else {
        cost.dac_before = true;
        cost.dac_between = same ? 0 : 1;
    }

    bool first_fixed = first.pixel_mode == PixelMode::FIXED;
    bool second_fixed = second.pixel_mode == PixelMode::FIXED;
    if(settings.random_delay) {
        // The first needs to be reset to zero if it might have been the second before
        cost.num_delays = (first_fixed or second_fixed) ? 1 : 2;
    } else if(settings.delay != 0) {
        cost.num_delays = (first_fixed or second_fixed) ? 0 : 2;
    }
    return cost;
}

void TwoLEDGenerator::configure(const TwoLEDSettings& settings, uint32_t seed)
{
    settings_ = settings;
    rng_.set_seed(seed);
    pixels_ = board::fitted_pixels();
    for(int iled=0; iled<2; ++iled) {
        const auto& led = settings.leds[iled];
        fixed_[iled] = find_index(pixels_, led.pixel);
        intensity_distributions_[iled].set_uniform(led.min_intensity, led.max_intensity);
    }
    delay_distribution_.set_uniform(settings.min_delay, settings.max_delay);

    bool use_neighbors = settings.leds[1].pixel_mode == PixelMode::NEIGHBOR;
    first_pixels_.clear();
    neighbors_.clear();
    neighbors_start_.assign(1, 0);
    for(unsigned i=0; i<pixels_.size(); ++i) {
        if(use_neighbors) {
            auto neighbors = find_neighbors(pixels_[i]);
            for(const auto& neighbor : neighbors) {
                neighbors_.push_back(find_index(pixels_, neighbor));
            }
            neighbors_start_.push_back(neighbors_.size());
            if(neighbors.empty()) {
                continue;
            }
        }
        first_pixels_.push_back(i);
    }
    next_first_ = next_second_ = 0;
}

void TwoLEDGenerator::choose_pixels(unsigned& first, unsigned& second)
{
    const PixelMode first_mode = settings_.leds[0].pixel_mode;
    const PixelMode second_mode = settings_.leds[1].pixel_mode;

    if(first_mode == PixelMode::RANDOM
            and (second_mode == PixelMode::FIXED or second_mode == PixelMode::SEQUENCE)) {
        // Second is known already, so choose first to be different
        second = fixed_[1];
        if(second_mode == PixelMode::SEQUENCE) {
            second = next_second_;
            next_second_ = next_in_sequence(second);
        }
        first = random_pixel_except(second);
        return;
    }

    if(first_mode == PixelMode::SEQUENCE and second_mode == PixelMode::SEQUENCE) {
        // All possible pairs: the first changes once the second has been through all
        if(next_second_ == next_first_) {
            ++next_second_;
        }
        if(next_second_ >= pixels_.size()) {
            next_first_ = next_in_sequence(next_first_);
            next_second_ = (next_first_ == 0) ? 1 : 0;
        }
        first = next_first_;
        second = next_second_++;
        return;
    }

    if(first_mode == PixelMode::RANDOM) {
        first = first_pixels_[rng_.next_below(first_pixels_.size())];
    } else if(first_mode == PixelMode::SEQUENCE) {
        do {
            first = first_pixels_[next_first_];
            if(++next_first_ == first_pixels_.size()) {
                next_first_ = 0;
            }
        } while(second_mode == PixelMode::FIXED and first == fixed_[1]);
    } else {
        first = fixed_[0];
    }

    if(second_mode == PixelMode::NEIGHBOR) {
        unsigned start = neighbors_start_[first];
        second = neighbors_[start + rng_.next_below(neighbors_start_[first+1] - start)];
    } else if(second_mode == PixelMode::RANDOM) {
        second = random_pixel_except(first);
    } else if(second_mode == PixelMode::SEQUENCE) {
        if(next_second_ == first) {
            next_second_ = next_in_sequence(next_second_);
        }
        second = next_second_;
        next_second_ = next_in_sequence(second);
    } else {
        second = fixed_[1];
    }
}

uint8_t TwoLEDGenerator::choose_intensity(int iled)
{
    return settings_.leds[iled].intensity_mode == IntensityMode::RANDOM ?
        intensity_distributions_[iled].next(rng_) : settings_.leds[iled].intensity;
}

void TwoLEDGenerator::generate(Event& event)
{
    event.interval = intervals_.next(rng_);

    unsigned pixels[2];
    choose_pixels(pixels[0], pixels[1]);

    PixelFlash flashes[2];
    for(int iled=0; iled<2; ++iled) {
        flashes[iled].row = pixels_[pixels[iled]].row;
        flashes[iled].col = pixels_[pixels[iled]].col;
    }
    flashes[0].intensity = choose_intensity(0);
    flashes[1].intensity = settings_.leds[1].intensity_mode == IntensityMode::SAME ?
        flashes[0].intensity : choose_intensity(1);
    flashes[0].delay = 0;
    flashes[1].delay = settings_.random_delay ?
        delay_distribution_.next(rng_) : settings_.delay;

    event.flashes.assign(flashes, flashes + 2);
}
