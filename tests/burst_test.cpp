// Test of sequences for burst pulse mode: that the spacing is constant however they are
// divided between buffers, and that exactly the number requested are sent.
#include <cmath>
#include <cstdio>
#include <string>

#include "fake.hpp"
#include "flasher.hpp"
#include "board.hpp"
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
    board::EventTimings timings;
    timings.trigger = trigger_ns;
    board::set_event_timings(timings);
    BurstGenerator generator;
    generator.configure(settings, frequency);
    generator.start(clock_hz);

    const uint32_t period = std::max(BurstGenerator::period(frequency, clock_hz),
        BurstGenerator::min_period(clock_hz));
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
    bool started = false;
    while(num_after < 5) {
        uint32_t n = 0;
        auto& buffer = buffers[ibuffer++ % 4];
        size_t num_words = generator.fill(buffer.data(), max_words, clock_hz/20, n);
        safe = safe and num_words > 0 and num_words <= max_words and num_words % 2 == 0;
        for(size_t i=0; i<num_words; i+=2) {
            const uint32_t new_pins = buffer[i];
            const uint64_t cycles = uint64_t(buffer[i+1]) + STEP_OVERHEAD;
            // The delay line is programmed only before the pixel is first connected
            started = started or (new_pins & connect);
            const uint32_t serial = (1U << SPI_CLK_PIN) | (1U << SPI_DOUT_PIN) | (1U << SPI_COL_EN_PIN);
            safe = safe and (new_pins & ~(connect | trigger | (started ? 0 : serial)) & ~address) == 0;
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

// All words of a burst, from the first trigger if start is false
std::vector<uint32_t> get_words(const BurstSettings& settings, bool start)
{
    BurstGenerator generator;
    generator.configure(settings, 2e6);
    generator.start(150000000);
    std::vector<std::vector<uint32_t>> buffers(4, std::vector<uint32_t>(1024));
    std::vector<uint32_t> words;
    int num_triggers = 0;
    for(unsigned i=0; num_triggers < settings.num_pulses; ++i) {
        uint32_t n = 0;
        auto& buffer = buffers[i % 4]; // Reused, as by the event player
        size_t num_words = generator.fill(buffer.data(), buffer.size(), 7500000, n);
        words.insert(words.end(), buffer.begin(), buffer.begin() + num_words);
        num_triggers += n;
    }
    if(not start) {
        size_t first = 0;
        while(not ((words[first] >> TRIG_PIN) & 1)) {
            first += 2;
        }
        words.erase(words.begin(), words.begin() + first);
    }
    return words;
}

void test_disconnect()
{
    const uint32_t connect = 1U << DAC_EN_PIN;
    const uint32_t trigger = 1U << TRIG_PIN;
    BurstSettings settings;
    settings.num_pulses = 3000;
    const auto words_off = get_words(settings, true);
    settings.drop_dac_enable = true;
    const auto words_on = get_words(settings, true);

    bool same_size = words_off.size() == words_on.size();
    bool only_connect_differs = same_size;
    bool connected_when_off = true;
    bool disconnected_when_on = true;
    int num_triggers = 0;
    for(size_t i=0; same_size and i<words_off.size(); i+=2) {
        const bool is_trigger = words_off[i] & trigger;
        num_triggers += is_trigger;
        // Last trigger always disconnects the pixel
        const bool is_changed = is_trigger and num_triggers < settings.num_pulses;
        only_connect_differs = only_connect_differs and words_off[i+1] == words_on[i+1]
            and (words_off[i] ^ words_on[i]) == (is_changed ? connect : 0);
        if(is_changed) {
            connected_when_off = connected_when_off and (words_off[i] & connect);
            disconnected_when_on = disconnected_when_on and not (words_on[i] & connect);
        }
    }
    check(num_triggers == settings.num_pulses and connected_when_off, "disconnect off: connected in triggers");
    check(disconnected_when_on, "disconnect on: not connected in triggers");
    check(only_connect_differs, "disconnect: nothing else is different");
}

void test_delay(int delay, uint32_t settle_ns, uint32_t clock_hz)
{
    board::EventTimings timings;
    timings.delay_settle = settle_ns;
    board::set_event_timings(timings);

    BurstSettings settings;
    settings.row = 9;
    settings.col = 14;
    settings.num_pulses = 600;
    settings.delay = delay;
    BurstGenerator generator;
    generator.configure(settings, 1e6);
    generator.start(clock_hz);
    std::vector<uint32_t> buffer(1024);
    uint32_t n = 0;
    size_t num_words = generator.fill(buffer.data(), buffer.size(), clock_hz/20, n);

    // Model of the delay line, up to the first trigger
    const uint32_t address = (9U << ROW_A_BASE_PIN) | (14U << COL_A_BASE_PIN);
    auto is_on = [](uint32_t pins, int pin) { return ((pins >> pin) & 1) != 0; };
    uint32_t pins = 0;
    uint64_t time = 0;
    uint64_t programmed = 0;
    uint64_t connected = 0;
    int shift_register = 0;
    int value = -1;
    int num_clocks = 0;
    bool ok = true;
    for(size_t i=0; i<num_words and not is_on(buffer[i], TRIG_PIN); i+=2) {
        const uint32_t new_pins = buffer[i];
        ok = ok and (new_pins & (0xFFU << ROW_A_BASE_PIN)) == address;
        if(is_on(new_pins, SPI_CLK_PIN) and not is_on(pins, SPI_CLK_PIN)) {
            ok = ok and is_on(new_pins, SPI_COL_EN_PIN);
            shift_register = ((shift_register << 1) | is_on(new_pins, SPI_DOUT_PIN)) & 0xFF;
            ++num_clocks;
        }
        if(not is_on(new_pins, SPI_COL_EN_PIN) and is_on(pins, SPI_COL_EN_PIN)) {
            value = shift_register;
            programmed = time;
        }
        if(is_on(new_pins, DAC_EN_PIN) and not is_on(pins, DAC_EN_PIN)) {
            connected = time;
        }
        pins = new_pins;
        time += uint64_t(buffer[i+1]) + STEP_OVERHEAD;
    }
    const uint64_t settle = uint64_t(settle_ns)*clock_hz/1000000000;
    check(ok and value == delay and num_clocks == 8, "delay " + std::to_string(delay) + " programmed");
    check(programmed > 0 and connected >= programmed + settle and time > connected,
        "settled for " + std::to_string(settle_ns) + " ns before connecting, and first trigger");

    // Pulses do not depend on it
    const auto words = get_words(settings, false);
    settings.delay = 0;
    check(words == get_words(settings, false), "pulses are the same as without a delay");
    board::set_event_timings(board::EventTimings());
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
    test(1e6, 1000, 60, 125000000, 80);
    test_disconnect();
    for(int delay : { 0, 1, 128, 0xA5, 255 }) {
        test_delay(delay, 50000, 150000000);
        test_delay(delay, 3210, 125000000);
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
