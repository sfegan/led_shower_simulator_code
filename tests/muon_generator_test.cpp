// Test of cosmic rays and muons: shapes of rings, rates and intervals of the two types,
// and that events can be prepared in the time that is allowed for them.
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>

#include "board.hpp"
#include "event_player.hpp"
#include "fake.hpp"
#include "flasher.hpp"
#include "muon_generator.hpp"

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

constexpr uint32_t CLOCK = 150000000;
int failures = 0;

void check(bool ok, const std::string& what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    failures += !ok;
}

void test_shapes()
{
    const std::map<int,int> sizes = { {3,4}, {5,12}, {7,16}, {9,24}, {11,28}, {13,32} };
    for(const auto& size : sizes) {
        const auto ring = MuonGenerator::ring(size.first);
        std::set<std::pair<int,int>> pixels;
        for(const auto& p : ring) { pixels.insert({p.row, p.col}); }
        const int radius = (size.first - 1)/2;
        bool ok = int(ring.size()) == size.second and pixels.size() == ring.size()
            and ring.size() <= MuonGenerator::MAX_RING_PIXELS;
        int max = 0;
        for(const auto& p : pixels) {
            const double r = std::hypot(p.first, p.second);
            ok = ok and std::fabs(r - radius) < 0.5 and pixels.count({-p.first, p.second})
                and pixels.count({p.second, p.first});
            max = std::max(max, std::abs(p.first));
            // Closed: at least two neighbors in the ring, including diagonally
            int neighbors = 0;
            for(int i=-1; i<=1; ++i) {
                for(int j=-1; j<=1; ++j) {
                    neighbors += (i or j) and pixels.count({p.first+i, p.second+j});
                }
            }
            ok = ok and neighbors >= 2;
        }
        check(ok and 2*max + 1 == size.first, "ring of diameter " + std::to_string(size.first)
            + " has " + std::to_string(ring.size()) + " pixels, is closed and symmetric");
    }

    // Written out, to compare with the drawing
    const char* expected = "...###...\n.##...##.\n.#.....#.\n#.......#\n#.......#\n#.......#\n"
        ".#.....#.\n.##...##.\n...###...\n";
    std::string drawn;
    for(int r=-4; r<=4; ++r) {
        for(int c=-4; c<=4; ++c) {
            bool on = false;
            for(const auto& p : MuonGenerator::ring(9)) { on = on or (p.row == r and p.col == c); }
            drawn += on ? '#' : '.';
        }
        drawn += '\n';
    }
    check(drawn == expected, "ring of diameter 9 as drawn");
}

void test_events(const std::string& name, const MuonSettings& settings, int num_events)
{
    MuonGenerator generator;
    generator.configure(settings, 200, CLOCK, 77);
    EventSequenceBuilder builder(CLOCK);
    builder.reset(0, 0);
    std::vector<uint32_t> buffer(builder.max_words(generator.max_flashes()));
    const auto ring = MuonGenerator::ring(settings.diameter);

    // Centers that can give each set of pixels
    std::map<std::set<int>, std::set<int>> expected;
    for(int c=0; c<256; ++c) {
        if(not board::is_pixel_fitted(c/16, c%16) or (not settings.random_center
                and c != 16*settings.center.row + settings.center.col)) {
            continue;
        }
        std::set<int> cells;
        for(const auto& p : ring) {
            if(board::is_pixel_fitted(c/16 + p.row, c%16 + p.col)) {
                cells.insert(16*(c/16 + p.row) + c%16 + p.col);
            }
        }
        if(not cells.empty()) { expected[cells].insert(c); }
    }

    double time = 0;
    double last[2] = { 0, 0 };
    double sum[2] = { 0, 0 };
    double sum2[2] = { 0, 0 };
    int number[2] = { 0, 0 };
    int partial = 0;
    int late = 0;
    int bad = 0;
    int bright = 0;
    int dark = 0;
    std::set<int> cosmic_intensities;
    std::set<int> cosmic_pixels;
    std::set<int> centers;
    double axis[2] = { 0, 0 };
    Event event;
    for(int i=0; i<num_events; ++i) {
        generator.generate(event);
        const uint64_t interval = event.interval;
        const auto flashes = event.flashes;
        const size_t num_words = builder.append(event, buffer.data());
        uint64_t duration = 0;
        for(size_t j=1; j<num_words; j+=2) { duration += uint64_t(buffer[j]) + STEP_OVERHEAD; }
        late += duration != interval;

        // With rings of 3 or more pixels fitted a muon cannot be confused with a cosmic ray
        const bool muon = flashes.size() > 1 or settings.cosmic_rate == 0;
        time += double(interval)/CLOCK;
        const double dt = time - last[muon];
        last[muon] = time;
        sum[muon] += dt;
        sum2[muon] += dt*dt;
        ++number[muon];

        std::set<int> cells;
        for(const auto& f : flashes) {
            bad += not board::is_pixel_fitted(f.row, f.col) or f.delay != 0;
            cells.insert(16*f.row + f.col);
        }
        bad += flashes.empty() or cells.size() != flashes.size();
        if(muon) {
            partial += flashes.size() < ring.size();
            // Must be the ring around one of the pixels, less what is not fitted. Several
            // centers can give the same, if little of the ring is on the board.
            const auto possible = expected.find(cells);
            const bool found = possible != expected.end();
            if(found) { centers.insert(possible->second.begin(), possible->second.end()); }
            bad += not found;
            int max = 0;
            int min = 255;
            for(const auto& f : flashes) {
                max = std::max(max, int(f.intensity));
                min = std::min(min, int(f.intensity));
            }
            if(settings.gradient) {
                bad += max > settings.intensity;
                if(flashes.size() == ring.size()) {
                    // Pixels are not in all directions, so not quite the full range
                    bright += max >= 0.93*settings.intensity;
                    dark += min <= 0.07*settings.intensity;
                    // Opposite pixels add up to the full intensity
                    for(const auto& f : flashes) {
                        for(const auto& g : flashes) {
                            if(f.row + g.row == 2*(*centers.rbegin()/16) and not settings.random_center
                                    and f.col + g.col == 2*(*centers.rbegin()%16)) {
                                bad += std::abs(f.intensity + g.intensity - settings.intensity) > 1;
                            }
                        }
                    }
                }
                for(const auto& f : flashes) {
                    if(f.intensity == max) { axis[0] += f.row; axis[1] += f.col; break; }
                }
            } else {
                bad += max != settings.intensity or min != settings.intensity;
            }
        } else {
            cosmic_intensities.insert(flashes[0].intensity);
            cosmic_pixels.insert(*cells.begin());
            bad += flashes[0].intensity > 200;
        }
    }

    const double rates[2] = { settings.cosmic_rate, settings.muon_rate };
    bool ok = true;
    std::string text;
    for(int i : { 0, 1 }) {
        const double rate = number[i]/time;
        const double error = rates[i] > 0 ? std::fabs(rate/rates[i] - 1)*std::sqrt(number[i]) : 0;
        ok = ok and (rates[i] > 0 ? error < 4.5 : number[i] == 0);
        if(number[i] > 1000) {
            const double mean = sum[i]/number[i];
            const double rms = std::sqrt(sum2[i]/number[i] - mean*mean)/mean;
            // Less than for a Poisson process by the fraction of time needed by the board,
            // or by less than that for each type if there are two
            const double busy = settings.cosmic_rate*MuonGenerator::cosmic_time(CLOCK)
                + settings.muon_rate*MuonGenerator::muon_time(settings, CLOCK);
            const bool only_one = rates[1-i] == 0;
            ok = ok and rms < 1.05 and rms > 0.95 - busy and (not only_one or std::fabs(rms - 1 + busy) < 0.03);
            text += (i ? " muons " : " cosmic rays ") + std::to_string(rate) + " Hz (rms/mean "
                + std::to_string(rms).substr(0, 5) + ")";
        }
    }
    check(ok, name + ": rates" + text);
    check(bad == 0, name + ": pixels and intensities");
    check(late <= 1, name + ": events prepared in time"); // The first can be late
    if(settings.muon_rate > 0) {
        const size_t num_fitted = board::fitted_pixels().size();
        if(settings.random_center) {
            check(centers.size() > 0.9*num_fitted and partial > 0,
                name + ": " + std::to_string(centers.size()) + " different centers, "
                + std::to_string(100*partial/number[1]) + "% incomplete");
        } else {
            check(centers.size() == 1, name + ": fixed center");
        }
        if(settings.gradient and not settings.random_center) {
            const double mean_row = axis[0]/number[1] - settings.center.row;
            const double mean_col = axis[1]/number[1] - settings.center.col;
            check(bright == number[1] and dark == number[1] and std::hypot(mean_row, mean_col) < 0.3,
                name + ": from dark to bright, in random directions");
        }
    }
    if(settings.cosmic_rate > 0) {
        check(cosmic_intensities.size() == 201 and cosmic_pixels.size() == board::fitted_pixels().size(),
            name + ": all pixels and intensities of cosmic rays");
    }
}

// Long intervals are divided between buffers, which must not change them, or the count
void test_sequence()
{
    MuonSettings settings;
    settings.cosmic_rate = 3;
    settings.muon_rate = 1;
    MuonGenerator generator;
    MuonGenerator reference;
    generator.configure(settings, 255, CLOCK, 5);
    reference.configure(settings, 255, CLOCK, 5);
    EventSequenceGenerator sequence;
    sequence.set_event_generator(&generator);
    sequence.start(CLOCK);

    const uint64_t max_duration = CLOCK/20;
    std::vector<uint32_t> buffer(EventPlayer::BUFFER_WORDS);
    std::vector<uint64_t> triggers;
    uint64_t time = 0;
    uint64_t longest = 0;
    uint32_t pins = 0;
    uint32_t num_triggers = 0;
    uint32_t num_marked = 0;
    bool safe = true;
    while(num_triggers < 1000) {
        uint32_t n = 0;
        const size_t num_words = sequence.fill(buffer.data(), buffer.size(), max_duration, n);
        num_triggers += n;
        num_marked += sequence.num_marked();
        const uint64_t start = time;
        for(size_t i=0; i<num_words; i+=2) {
            if(((buffer[i] & ~pins) >> TRIG_PIN) & 1) { triggers.push_back(time); }
            pins = buffer[i];
            time += uint64_t(buffer[i+1]) + STEP_OVERHEAD;
        }
        longest = std::max(longest, time - start);
        safe = safe and num_words > 0 and pins == 0;
    }
    uint32_t expected_marked = 0;
    bool same = triggers.size() == num_triggers;
    Event event;
    for(size_t i=0; same and i<triggers.size(); ++i) {
        event.marked = false;
        reference.generate(event);
        expected_marked += event.flashes.size() > 1;
        same = i == 0 or triggers[i] - triggers[i-1] == event.interval;
    }
    check(same, "long intervals are exact");
    check(num_marked == expected_marked and num_marked > 150 and num_marked < 350,
        "muons are counted: " + std::to_string(num_marked) + " of " + std::to_string(num_triggers));
    check(safe and longest < 2*max_duration, "longest buffer is "
        + std::to_string(longest*1000/CLOCK) + " ms, all are safe at the end");
}

int main()
{
    test_sequence();
    test_shapes();
    check(EventSequenceBuilder::max_words(MuonGenerator::MAX_RING_PIXELS) <= EventPlayer::BUFFER_WORDS,
        "largest event fits in a buffer");

    MuonSettings settings;
    settings.cosmic_rate = 1000;
    settings.muon_rate = 100;
    settings.diameter = 9;
    test_events("mixture", settings, 200000);
    settings.gradient = true;
    settings.random_center = false;
    settings.intensity = 180;
    test_events("gradient, fixed center", settings, 200000);
    settings.cosmic_rate = 0;
    settings.random_center = true;
    settings.diameter = 13;
    settings.muon_rate = 50;
    test_events("only muons", settings, 50000);
    settings.cosmic_rate = 50000;
    settings.muon_rate = 0;
    test_events("only cosmic rays", settings, 200000);
    settings.cosmic_rate = 20000;
    settings.muon_rate = 2000;
    settings.diameter = 5;
    test_events("high rates", settings, 200000);

    board::set_version(board::Version::PROTOTYPE_64);
    settings.cosmic_rate = 0;
    settings.muon_rate = 10;
    settings.diameter = 7;
    settings.gradient = false;
    test_events("prototype", settings, 20000);
    printf("%d failures\n", failures);
    return failures != 0;
}
