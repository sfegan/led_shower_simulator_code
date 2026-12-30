#include <algorithm>
#include <cmath>
#include <set>

#include "build_date.hpp"
#include "muon_generator.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    EventCost cosmic_cost()
    {
        EventCost cost;
        cost.dac_before = true;
        return cost;
    }

    EventCost muon_cost(const MuonSettings& settings)
    {
        EventCost cost;
        cost.num_flashes = MuonGenerator::ring(settings.diameter).size();
        cost.dac_before = true;
        cost.dac_between = settings.gradient ? cost.num_flashes - 1 : 0;
        return cost;
    }
}

std::vector<MuonGenerator::Offset> MuonGenerator::ring(int diameter)
{
    const int radius = (diameter - 1)/2;
    std::set<std::pair<int,int>> pixels; // Removes duplicates
    auto add = [&pixels](int a, int b) {
        for(int i : { -a, a }) {
            for(int j : { -b, b }) {
                pixels.insert({i, j});
                pixels.insert({j, i});
            }
        }
    };
    // Pixel closest to the circle in each column where it is mostly horizontal, and the
    // same for rows. For a diameter of 3 this gives a diamond of four pixels.
    for(int x=0; x<=radius; ++x) {
        const int y = std::lround(std::sqrt(float(radius*radius - x*x)));
        if(x <= y) {
            add(x, y);
        }
    }
    std::vector<Offset> offsets;
    for(const auto& pixel : pixels) {
        offsets.push_back({pixel.first, pixel.second});
    }
    return offsets;
}

int MuonGenerator::num_fitted(const std::vector<Offset>& ring, const board::Pixel& center)
{
    return std::count_if(ring.begin(), ring.end(), [&center](const Offset& offset) {
        return board::is_pixel_fitted(center.row + offset.row, center.col + offset.col); });
}

double MuonGenerator::cosmic_time(uint32_t clock_hz)
{
    return double(EventSequenceBuilder(clock_hz).min_interval(cosmic_cost()))/clock_hz;
}

double MuonGenerator::muon_time(const MuonSettings& settings, uint32_t clock_hz)
{
    return double(EventSequenceBuilder(clock_hz).min_interval(muon_cost(settings)))/clock_hz;
}

void MuonGenerator::configure(const MuonSettings& settings, int max_cosmic_intensity,
    uint32_t clock_hz, uint32_t seed)
{
    settings_ = settings;
    rng_.set_seed(seed);
    cosmic_intensity_.set_uniform(0, max_cosmic_intensity);
    pixels_ = board::fitted_pixels();

    ring_.clear();
    const auto offsets = ring(settings.diameter);
    for(const auto& offset : offsets) {
        const float r = std::sqrt(float(offset.row*offset.row + offset.col*offset.col));
        ring_.push_back({offset, offset.col/r, offset.row/r});
    }
    centers_.clear();
    for(const auto& pixel : pixels_) {
        if(num_fitted(offsets, pixel) > 0) {
            centers_.push_back(pixel);
        }
    }

    // Two independent Poisson processes are the same as a single one, with the sum of
    // the rates, in which the type of each event is random
    const double total_rate = double(settings.cosmic_rate) + settings.muon_rate;
    const double muon_probability = settings.muon_rate/total_rate;
    muon_threshold_ = muon_probability*4294967296.0;

    // As the board needs some time for each event, add a random time to that so that the
    // average rates are those requested
    const EventSequenceBuilder builder(clock_hz);
    min_cosmic_interval_ = builder.min_interval(cosmic_cost());
    min_muon_interval_ = builder.min_interval(muon_cost(settings));
    const double mean_min_interval = (1 - muon_probability)*min_cosmic_interval_
        + muon_probability*min_muon_interval_;
    mean_random_interval_ = std::max(clock_hz/total_rate - mean_min_interval, 0.0);
}

void MuonGenerator::generate(Event& event)
{
    event.interval = (mean_random_interval_*exponential_.next(rng_))
        >> ExponentialDistribution::FRACTION_BITS;
    event.flashes.clear();
    if(rng_.next() < muon_threshold_) {
        event.interval += min_muon_interval_;
        generate_muon(event);
        event.marked = true;
    } else {
        event.interval += min_cosmic_interval_;
        generate_cosmic(event);
    }
}

void MuonGenerator::generate_cosmic(Event& event)
{
    const auto& pixel = pixels_[rng_.next_below(pixels_.size())];
    event.flashes.push_back({uint8_t(pixel.row), uint8_t(pixel.col),
        uint8_t(cosmic_intensity_.next(rng_)), 0});
}

void MuonGenerator::generate_muon(Event& event)
{
    const board::Pixel center = settings_.random_center ?
        centers_[rng_.next_below(centers_.size())] : settings_.center;

    float axis_x = 0;
    float axis_y = 0;
    if(settings_.gradient) {
        const float angle = rng_.next()*(6.2831853f/4294967296.0f);
        axis_x = std::cos(angle);
        axis_y = std::sin(angle);
    }

    for(const auto& pixel : ring_) {
        const int row = center.row + pixel.offset.row;
        const int col = center.col + pixel.offset.col;
        if(not board::is_pixel_fitted(row, col)) {
            continue;
        }
        int intensity = settings_.intensity;
        if(settings_.gradient) {
            // Position along axis is from -1 to 1
            const float position = pixel.x*axis_x + pixel.y*axis_y;
            intensity = std::lround(0.5f*(1 + position)*settings_.intensity);
        }
        event.flashes.push_back({uint8_t(row), uint8_t(col), uint8_t(intensity), 0});
    }
}
