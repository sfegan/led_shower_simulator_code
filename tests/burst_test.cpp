// Test of sequences for burst pulse mode: that the spacing is constant however they are
// divided between buffers, and that exactly the number requested are sent.
#include <cmath>
#include <cstdio>
#include <string>

#include "fake.hpp"
#include "flasher.hpp"
#include "burst_generator.hpp"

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

void test(double frequency, int num_pulses, float trigger_ns, uint32_t clock_hz, size_t max_words)
{
    BurstSettings settings;
    settings.row = 15;
    settings.col = 3;
    settings.num_pulses = num_pulses;
    settings.trigger_time_ns = trigger_ns;
    BurstGenerator generator;
    generator.configure(settings, frequency);
    generator.start(clock_hz);

    const uint32_t period = std::max(BurstGenerator::period(frequency, clock_hz),
        BurstGenerator::min_period(settings, clock_hz));
    const int num_expected = num_pulses > 0 ? num_pulses : 5000;
    const uint32_t address = (15U << ROW_A_BASE_PIN) | (3U << COL_A_BASE_PIN);
    const uint32_t connect = 1U << DAC_EN_PIN;
    const uint32_t trigger = 1U << TRIG_PIN;

    // Used in turn, keeping their contents, as by the event player
    std::vector<std::vector<uint32_t>> buffers(4, std::vector<uint32_t>(max_words));
    unsigned ibuffer = 0;
    uint64_t time = 0;
    uint64_t last_rise = 0;
    int num_rises = 0;
    int num_triggers = 0;
    int num_after = 0;
    uint32_t pins = 0;
    bool spacing = true;    // Between triggers
    bool widths = true;     // Of triggers, and time to charge
    bool safe = true;       // Trigger is off at end of each buffer
    bool charged = false;
    while(num_after < 5) {
        uint32_t n = 0;
        auto& buffer = buffers[ibuffer++ % 4];
        size_t num_words = generator.fill(buffer.data(), max_words, clock_hz/20, n);
        safe = safe and num_words > 0 and num_words <= max_words and num_words % 2 == 0;
        for(size_t i=0; i<num_words; i+=2) {
            const uint32_t new_pins = buffer[i];
            const uint64_t cycles = uint64_t(buffer[i+1]) + STEP_OVERHEAD;
            safe = safe and (new_pins & ~(connect | trigger) & ~address) == 0;
            if((new_pins & trigger) and not (pins & trigger)) {
                if(num_rises > 0) {
                    spacing = spacing and time - last_rise == period;
                }
                last_rise = time;
                ++num_rises;
                widths = widths and charged;
                charged = false;
                widths = widths and cycles >= uint64_t(std::lround(trigger_ns*1e-9*clock_hz));
            }
            if((new_pins & connect) and not (new_pins & trigger)) {
                charged = true;
                widths = widths and cycles >= uint64_t(39e-9*clock_hz);
            }
            pins = new_pins;
            time += cycles;
        }
        safe = safe and not (pins & trigger);
        num_triggers += n;
        num_after += num_triggers >= num_expected;
        if(num_pulses == 0 and num_triggers >= num_expected) {
            break;
        }
    }
    const std::string name = std::to_string(int(frequency)) + " Hz, " + (num_pulses > 0 ?
        std::to_string(num_pulses) + " pulses" : "continuous") + ": ";
    check(spacing and widths and safe, name + "spacing of " + std::to_string(period) + " cycles, widths and safety");
    if(num_pulses > 0) {
        // Must be empty and disconnected, or stopping would make another flash
        check(num_rises == num_pulses and num_triggers == num_pulses and not charged
            and pins == 0, name + "exact number, and pixel left empty");
    } else {
        check(num_rises == num_triggers and (pins & connect), name + "continues");
    }
}

int main()
{
    for(uint32_t clock : { 125000000U, 150000000U }) {
        for(int n : { 0, 1, 2, 3, 254, 255, 256, 257, 511, 512, 100000 }) {
            test(2e6, n, 60, clock, 1024);
        }
    }
    test(5e6, 12345, 60, 125000000, 1024);
    test(12.5e6, 12345, 40, 125000000, 1024);
    test(12.5e6, 5432, 40, 150000000, 1024);
    test(12.5e6, 0, 40, 125000000, 1024);
    test(1e9, 1000, 40, 125000000, 1024);  // Limited to maximum
    test(1e6, 777, 900, 125000000, 1024);
    test(1234.5, 300, 60, 125000000, 1024);
    test(3, 7, 60, 125000000, 1024);
    test(1e6, 1000, 60, 125000000, 16);
    printf("%d failures\n", failures);
    return failures != 0;
}
