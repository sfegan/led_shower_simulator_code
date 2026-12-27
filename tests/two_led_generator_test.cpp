// Test generator of two LED events, for all combinations of modes: that the pixels
// are correct, and that events can really be played at the maximum rate it claims.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>

#include "board.hpp"
#include "fake.hpp"
#include "two_led_generator.hpp"

uint32_t dirs = 0;
uint64_t now_us = 1;
uint32_t gpio = 0;
bool irq_on = true;
std::deque<Key> keys;
std::string screen;
std::vector<uint8_t> flash_memory(PICO_FLASH_SIZE_BYTES, 0xFF);
uint8_t* flash_mem = flash_memory.data();
void flash_range_erase(uint32_t, size_t) { }
void flash_range_program(uint32_t, const uint8_t*, size_t) { }
void setg(uint32_t g) { gpio = g; }

int failures = 0;

void check(bool ok, const std::string& what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    failures += !ok;
}

int cell(const PixelFlash& f) { return 16*f.row + f.col; }

bool are_neighbors(int a, int b)
{
    return a != b and std::abs(a/16 - b/16) <= 1 and std::abs(a%16 - b%16) <= 1;
}

int main()
{
    constexpr uint32_t CLOCK = 125000000;
    const PixelMode FIXED = PixelMode::FIXED, RANDOM = PixelMode::RANDOM,
        SEQUENCE = PixelMode::SEQUENCE, NEIGHBOR = PixelMode::NEIGHBOR;

    int num_combinations = 0;
    int bad_pixels = 0;
    int bad_intervals = 0;
    int bad_values = 0;
    for(auto version : { board::Version::FULL_256, board::Version::PROTOTYPE_64 }) {
        board::set_version(version);
        for(auto mode1 : { FIXED, RANDOM, SEQUENCE })
        for(auto mode2 : { FIXED, RANDOM, SEQUENCE, NEIGHBOR })
        for(auto intensity1 : { IntensityMode::FIXED, IntensityMode::RANDOM })
        for(auto intensity2 : { IntensityMode::FIXED, IntensityMode::RANDOM, IntensityMode::SAME })
        for(int delay_mode = 0; delay_mode < 3; ++delay_mode)
        for(bool equal : { false, true })
        {
            TwoLEDSettings settings;
            settings.leds[0].pixel_mode = mode1;
            settings.leds[1].pixel_mode = mode2;
            settings.leds[0].pixel = { 7, 7 };
            settings.leds[1].pixel = { 0, 0 };
            settings.leds[0].intensity_mode = intensity1;
            settings.leds[1].intensity_mode = intensity2;
            settings.leds[0].intensity = 100;
            settings.leds[1].intensity = equal ? 100 : 200;
            settings.min_intensity = 20;
            settings.max_intensity = 99;
            settings.random_delay = delay_mode == 2;
            settings.delay = delay_mode == 1 ? 40 : 0;
            settings.min_delay = 10;
            settings.max_delay = 30;

            EventSequenceBuilder builder(CLOCK);
            uint64_t min_interval = builder.min_interval(TwoLEDGenerator::event_cost(settings));
            TwoLEDGenerator generator;
            generator.configure(settings, 1 + num_combinations);
            generator.intervals().configure(false, 1e9, CLOCK, min_interval);
            builder.reset(0, generator.initial_delay());

            uint32_t buffer[1000];
            Event event;
            for(int i=0; i<700; ++i) {
                generator.generate(event);
                PixelFlash a = event.flashes[0];
                PixelFlash b = event.flashes[1];
                bool ok = event.flashes.size() == 2 and cell(a) != cell(b)
                    and board::is_pixel_fitted(a.row, a.col) and board::is_pixel_fitted(b.row, b.col)
                    and (mode1 != FIXED or cell(a) == 7*16 + 7)
                    and (mode2 != FIXED or cell(b) == 0)
                    and (mode2 != NEIGHBOR or are_neighbors(cell(a), cell(b)));
                bad_pixels += !ok;

                ok = intensity1 == IntensityMode::FIXED ? a.intensity == 100 :
                    a.intensity >= 20 and a.intensity <= 99;
                ok = ok and (intensity2 == IntensityMode::SAME ? b.intensity == a.intensity :
                    intensity2 == IntensityMode::RANDOM ? b.intensity >= 20 and b.intensity <= 99 :
                    b.intensity == (equal ? 100 : 200));
                ok = ok and a.delay == 0 and (settings.random_delay ?
                    b.delay >= 10 and b.delay <= 30 : b.delay == settings.delay);
                bad_values += !ok;

                size_t num_words = builder.append(event, buffer);
                uint64_t duration = 0;
                for(size_t j=1; j<num_words; j+=2) {
                    duration += uint64_t(buffer[j]) + EventSequenceBuilder::STEP_OVERHEAD;
                }
                // The first may take longer, as the board is not in its usual state
                if(i > 0 and duration != event.interval) {
                    if(bad_intervals++ < 5) {
                        printf("      modes %d %d, intensities %d %d %d, delay %d: event %d takes %llu, not %llu\n",
                            int(mode1), int(mode2), int(intensity1), int(intensity2), equal, delay_mode,
                            i, (unsigned long long)duration, (unsigned long long)event.interval);
                    }
                }
            }
            ++num_combinations;
        }
    }
    check(bad_pixels == 0, "pixels fitted, different and as requested, in all "
        + std::to_string(num_combinations) + " combinations");
    check(bad_values == 0, "intensities and delays as requested");
    check(bad_intervals == 0, "no event takes longer than the minimum interval");

    // Coverage of the pixels, for each version of the board
    for(auto version : { board::Version::FULL_256, board::Version::PROTOTYPE_64 }) {
        board::set_version(version);
        const int n = board::fitted_pixels().size();
        const std::string name = " (" + std::to_string(n) + " LEDs)";
        auto run = [](PixelMode mode1, PixelMode mode2, int num_events) {
            TwoLEDSettings settings;
            settings.leds[0].pixel_mode = mode1;
            settings.leds[1].pixel_mode = mode2;
            settings.leds[0].pixel = { 7, 7 };
            settings.leds[1].pixel = { 0, 0 };
            TwoLEDGenerator generator;
            generator.configure(settings, 5);
            generator.intervals().configure(false, 100, CLOCK, 1000);
            std::vector<std::pair<int,int>> pairs;
            Event event;
            for(int i=0; i<num_events; ++i) {
                generator.generate(event);
                pairs.push_back({cell(event.flashes[0]), cell(event.flashes[1])});
            }
            return pairs;
        };
        auto distinct = [](const std::vector<std::pair<int,int>>& pairs) {
            return std::set<std::pair<int,int>>(pairs.begin(), pairs.end()).size(); };

        auto pairs = run(FIXED, SEQUENCE, 2*(n-1));
        bool ok = distinct(pairs) == size_t(n-1);
        for(int i=0; i<n-1; ++i) {
            ok = ok and pairs[i] == pairs[i+n-1] and (i == 0 or pairs[i].second > pairs[i-1].second);
        }
        check(ok, "reference and sequence: all others in order, repeated" + name);

        pairs = run(SEQUENCE, FIXED, 2*(n-1));
        ok = distinct(pairs) == size_t(n-1);
        for(int i=0; i<n-1; ++i) {
            ok = ok and pairs[i] == pairs[i+n-1];
        }
        check(ok, "sequence and reference: all others, repeated" + name);

        pairs = run(SEQUENCE, SEQUENCE, n*(n-1) + 5);
        ok = distinct(pairs) == size_t(n*(n-1));
        for(int i=0; i<5; ++i) {
            ok = ok and pairs[i] == pairs[n*(n-1) + i];
        }
        check(ok, "both in sequence: each pair once, then repeated" + name);

        pairs = run(RANDOM, NEIGHBOR, 200000);
        std::map<int,int> first;
        std::map<std::pair<int,int>,int> both;
        for(const auto& p : pairs) { ++first[p.first]; ++both[p]; }
        const int num_first = n == 64 ? 60 : 256; // Corners of prototype have no neighbors
        double chi2 = 0;
        for(const auto& f : first) {
            double expected = 200000.0/num_first;
            chi2 += (f.second - expected)*(f.second - expected)/expected;
        }
        size_t num_pairs = 0;
        for(const auto& p : board::fitted_pixels()) {
            num_pairs += TwoLEDGenerator::find_neighbors(p).size();
        }
        printf("      neighbors: %zu first pixels, chi2 %.0f, %zu of %zu pairs\n",
            first.size(), chi2, both.size(), num_pairs);
        check(int(first.size()) == num_first and chi2 < num_first + 5*std::sqrt(2.0*num_first)
            and both.size() == num_pairs, "random and neighbor: uniform, all pairs found" + name);

        pairs = run(RANDOM, RANDOM, 400000);
        check(distinct(pairs) > 0.97*n*(n-1) and distinct(pairs) <= size_t(n*(n-1)),
            "both random: pairs found" + name);
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
