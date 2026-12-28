// Test of the sequences used to measure charging and leakage: that each phase lasts for
// exactly the time requested, however the steps are divided between buffers.
#include <cmath>
#include <cstdio>
#include <string>

#include "charge_test_generator.hpp"
#include "fake.hpp"
#include "flasher.hpp"

uint32_t dirs = 0;
uint64_t now_us = 1;
uint32_t gpio = 0;
bool irq_on = true;
std::deque<Key> keys;
std::string screen;
uint8_t* flash_mem = nullptr;
void flash_range_erase(uint32_t, size_t) { }
void flash_range_program(uint32_t, const uint8_t*, size_t) { }
void setg(uint32_t g) { gpio = g; }

int failures = 0;

void check(bool ok, const std::string& what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    failures += !ok;
}

struct Segment {
    uint32_t pins;
    uint64_t start;
    uint64_t duration;
};

void test(const std::string& name, float charge_us, float hold_ms, float trigger_us,
    float wait_ms, float frequency, size_t max_words, int num_cycles)
{
    constexpr uint32_t CLOCK = 125000000;
    ChargeTestSettings settings;
    settings.row = 7;
    settings.col = 12;
    settings.charge_time_us = charge_us;
    settings.hold_time_ms = hold_ms;
    settings.trigger_time_us = trigger_us;
    settings.wait_time_ms = wait_ms;
    settings.logger_frequency = frequency;
    ChargeTestGenerator generator;
    generator.configure(settings);
    generator.start(CLOCK);

    // Play the sequence, joining steps with the same pins
    std::vector<uint32_t> buffer(max_words);
    std::vector<Segment> segments;
    uint64_t time = 0;
    int num_triggers = 0;
    bool ok = true;
    while(num_triggers < num_cycles) {
        uint32_t n = 0;
        size_t num_words = generator.fill(buffer.data(), max_words, CLOCK/20, n);
        ok = ok and num_words > 0 and num_words % 2 == 0 and num_words <= max_words;
        // Must be safe if there is a delay before the next buffer
        uint32_t last_pins = buffer[num_words-2];
        ok = ok and not ((last_pins >> DAC_EN_PIN) & 1) and not ((last_pins >> TRIG_PIN) & 1);
        for(size_t i=0; i<num_words; i+=2) {
            uint64_t cycles = uint64_t(buffer[i+1]) + STEP_OVERHEAD;
            if(segments.empty() or segments.back().pins != buffer[i]) {
                segments.push_back({buffer[i], time, 0});
            }
            segments.back().duration += cycles;
            time += cycles;
        }
        num_triggers += n;
    }
    check(ok, name + ": buffers are valid, and end in a safe state");

    auto cycles = [](double seconds) { return std::llround(seconds*CLOCK); };
    const uint32_t address = (7U << ROW_A_BASE_PIN) | (12U << COL_A_BASE_PIN);
    const uint32_t logger = 1U << SPARE_PIN;
    bool times = true;
    bool pulses = true;
    int found = 0;
    uint64_t last_trigger_end = 0;
    for(size_t i=0; i<segments.size() and found<num_cycles; ++i) {
        if(segments[i].pins != (address | (1U << DAC_EN_PIN))) {
            continue;
        }
        times = times and std::llabs(int64_t(segments[i].duration) - cycles(charge_us*1e-6)) <= 1
            and std::llabs(int64_t(segments[i].start - last_trigger_end) - cycles(wait_ms*1e-3)) <= 1;
        uint64_t hold_start = segments[i].start + segments[i].duration;
        uint64_t num_pulses = 0;
        for(++i; i<segments.size() and segments[i].pins != (address | (1U << TRIG_PIN)); ++i) {
            if(segments[i].pins == (address | logger)) {
                double expected = num_pulses*std::llround(CLOCK/double(frequency));
                pulses = pulses and std::fabs(segments[i].start - hold_start - expected) <= 4
                    and segments[i].duration <= uint64_t(cycles(0.01)) + 4;
                ++num_pulses;
            } else {
                pulses = pulses and segments[i].pins == address;
            }
        }
        double expected_pulses = frequency > 0 ? std::ceil(hold_ms*1e-3*frequency - 1e-4) : 0;
        pulses = pulses and std::fabs(num_pulses - expected_pulses) <= 1
            and (frequency == 0 or num_pulses > 0);
        times = times and std::llabs(int64_t(segments[i].start - hold_start) - cycles(hold_ms*1e-3)) <= 1
            and std::llabs(int64_t(segments[i].duration) - cycles(trigger_us*1e-6)) <= 1;
        last_trigger_end = segments[i].start + segments[i].duration;
        ++found;
    }
    check(times and found == num_cycles, name + ": charge, hold, trigger and wait times");
    check(pulses, name + ": logger pulses");
}

void test_scan(const std::string& name, HoldMode mode, float first_ms, float last_ms, int num,
    int repeats)
{
    constexpr uint32_t CLOCK = 125000000;
    ChargeTestSettings settings;
    settings.hold_mode = mode;
    settings.hold_time_ms = first_ms;
    settings.last_hold_time_ms = last_ms;
    settings.num_hold_times = num;
    settings.num_repeats = repeats;
    settings.wait_time_ms = 1;

    // What is expected, written out
    std::vector<double> expected;
    for(int i=0; i<num; ++i) {
        for(int j=0; j<repeats; ++j) {
            if(mode == HoldMode::INTERLEAVED) {
                expected.push_back(first_ms);
            }
            expected.push_back(first_ms*std::pow(double(last_ms)/first_ms, i/double(num-1)));
        }
    }

    ChargeTestGenerator generator;
    generator.configure(settings);
    generator.start(CLOCK);
    std::vector<uint32_t> buffer(1024);
    std::vector<double> holds;
    uint32_t num_triggers = 0;
    uint64_t hold = 0;
    int num_after = 0;
    bool idle = true;
    while(num_after < 10) {
        uint32_t n = 0;
        size_t num_words = generator.fill(buffer.data(), buffer.size(), CLOCK/20, n);
        for(size_t i=0; i<num_words; i+=2) {
            if((buffer[i] >> DAC_EN_PIN) & 1) {
                hold = 0;
                idle = idle and holds.size() < expected.size();
            } else if((buffer[i] >> TRIG_PIN) & 1) {
                holds.push_back(hold*1e3/CLOCK);
            } else {
                hold += uint64_t(buffer[i+1]) + STEP_OVERHEAD;
            }
        }
        num_triggers += n;
        num_after += num_triggers >= expected.size();
    }
    bool ok = holds.size() == expected.size() and num_triggers == expected.size()
        and ChargeTestGenerator::num_cycles(settings) == expected.size();
    for(size_t i=0; ok and i<holds.size(); ++i) {
        ok = std::fabs(holds[i] - expected[i]) < 1e-5 + 1e-6*expected[i]
            and std::fabs(ChargeTestGenerator::hold_time_ms(settings, i) - expected[i]) < 1e-6*expected[i];
    }
    check(ok, name + ": " + std::to_string(holds.size()) + " hold times as expected");
    check(idle, name + ": nothing charged after the end");
}

int main()
{
    test_scan("scan", HoldMode::SCAN, 1, 1000, 10, 7);
    test_scan("interleaved", HoldMode::INTERLEAVED, 1, 1000, 10, 7);
    test_scan("two times", HoldMode::INTERLEAVED, 0.5, 50, 2, 1);
    test_scan("decreasing", HoldMode::SCAN, 30, 0.01, 31, 3);
    test("defaults", 1, 10, 0.2, 100, 0, 1024, 5);
    test("short charge", 0.05, 0.001, 0.05, 0.001, 0, 1024, 500);
    test("long charge and trigger", 1000, 1, 1000, 1, 1000, 1024, 20);
    test("slow pulses", 1, 1000, 0.2, 500, 10, 1024, 5);
    test("fast pulses", 1, 50, 0.2, 1, 100000, 1024, 5);
    test("one pulse", 1, 5, 0.2, 5, 1, 1024, 20);
    test("fraction of a period", 0.3, 12.345, 0.7, 3.21, 777.7, 1024, 50);
    test("small buffer", 0.3, 12.345, 0.7, 3.21, 5000, 16, 50);
    test("long hold", 1, 100000, 0.2, 100, 100, 1024, 2);
    printf("%d failures\n", failures);
    return failures != 0;
}
