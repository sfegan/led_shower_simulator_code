#include <algorithm>

#include "build_date.hpp"
#include "event_sequence.hpp"
#include "flasher.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Durations in ns, other than those that can be changed in the settings menu

    // DAC: setup and hold of up to 50ns, twice in each write
    constexpr uint32_t DAC_STEP_NS     = 100;

    // DS1124: limits for clock pulses, high or low, and for setup of data. The data need
    // not be held after the clock rises, but here it does not change until after it falls.
    constexpr uint32_t SERIAL_PULSE_NS  = 50;
    constexpr uint32_t SERIAL_SETUP_NS  = 30;
    constexpr uint32_t SERIAL_ENABLE_NS = 64;   // Decoders, and 50ns minimum for enable

    constexpr uint32_t ADDRESS_NS      = 100;   // Decoders and level shifters
    constexpr uint32_t RECOVER_NS      = 100;   // End of trigger to leave the DS1124

    constexpr uint32_t pin(int ipin) { return 1U << ipin; }

    uint32_t address_pins(const PixelFlash& flash)
    {
        return (uint32_t(flash.row) << ROW_A_BASE_PIN)
            | (uint32_t(flash.col) << COL_A_BASE_PIN);
    }

    // Number of steps in each part of the sequence
    constexpr unsigned DAC_STEPS    = 3;
    constexpr unsigned SERIAL_STEPS = 2 + 3*8 + 2;
    constexpr unsigned CHARGE_STEPS = 3;
    constexpr unsigned OTHER_STEPS  = 2 + 16; // Trigger, and wait of up to 16 x 2^32
}

SerialTiming::SerialTiming(uint32_t spi_clock_khz, uint32_t clock_hz)
{
    const uint32_t min_pulse = std::max(ns_to_cycles(SERIAL_PULSE_NS, clock_hz), STEP_OVERHEAD);
    const uint32_t min_setup = std::max(ns_to_cycles(SERIAL_SETUP_NS, clock_hz), STEP_OVERHEAD);
    const uint32_t min_low = std::max(min_pulse, min_setup + STEP_OVERHEAD);
    const uint32_t spi_hz = std::max(spi_clock_khz, uint32_t(1))*1000;
    const uint32_t cycles = std::max((clock_hz + spi_hz - 1)/spi_hz, min_pulse + min_low);

    // Three equal steps, unless the clock is too fast for this
    high = std::max(cycles/3, min_pulse);
    setup = std::max((cycles - high + 1)/2, min_setup);
    hold = cycles - high - setup;
    enable = std::max(high, ns_to_cycles(SERIAL_ENABLE_NS, clock_hz));
}

uint32_t SerialTiming::total() const
{
    return 4*enable + 8*period();
}

EventSequenceBuilder::EventSequenceBuilder(uint32_t clock_hz,
        const board::EventTimings& timings):
    clock_hz_(clock_hz),
    dac_step_(cycles(DAC_STEP_NS)),
    dac_settle_(cycles(timings.dac_settle)),
    serial_(timings.spi_clock_khz, clock_hz),
    delay_settle_(cycles(timings.delay_settle)),
    address_(cycles(ADDRESS_NS)),
    charge_(cycles(timings.charge)),
    disconnect_(cycles(timings.disconnect)),
    trigger_(cycles(timings.trigger)),
    recover_(cycles(RECOVER_NS))
{
    delays_.fill(0);
}

uint32_t EventSequenceBuilder::cycles(uint32_t ns) const
{
    return ns_to_cycles(ns, clock_hz_);
}

void EventSequenceBuilder::reset(int main_dac, int delay)
{
    main_dac_ = main_dac;
    delays_.fill(delay);
}

size_t EventSequenceBuilder::max_words(unsigned num_flashes)
{
    return 2*(num_flashes*(DAC_STEPS + 1 + SERIAL_STEPS + CHARGE_STEPS) + OTHER_STEPS);
}

uint64_t EventSequenceBuilder::min_interval(const EventCost& cost) const
{
    uint64_t dac = cost.dac_before ? DAC_STEPS*dac_step_ : 0;
    uint64_t serial = cost.num_delays*uint64_t(serial_.total());
    uint64_t settle = STEP_OVERHEAD;
    if(cost.num_delays > 0) {
        settle = std::max(settle, uint64_t(delay_settle_));
    }
    if(cost.dac_before and dac_settle_ > serial) {
        settle = std::max(settle, dac_settle_ - serial);
    }
    uint64_t charge = cost.num_flashes*uint64_t(address_ + charge_ + disconnect_)
        + cost.dac_between*uint64_t(DAC_STEPS*dac_step_ + dac_settle_);
    return recover_ + dac + serial + settle + charge + trigger_;
}

inline void EventSequenceBuilder::step(uint32_t pins, uint64_t cycles)
{
    elapsed_ += cycles;
    next_word_ = write_step(next_word_, pins, cycles);
}

void EventSequenceBuilder::write_dac(uint32_t pins, int value)
{
    // The MAIN DAC is selected when both of the selection lines are low
    pins |= uint32_t(value) << VDAC_BASE_PIN;
    step(pins, dac_step_);
    step(pins | pin(DAC_WR_PIN), dac_step_);
    step(pins, dac_step_);
    main_dac_ = value;
}

static uint32_t* write_delay_program(uint32_t* next_word, const PixelFlash& flash,
    const SerialTiming& timing)
{
    // The address must only change while the clock and enable are low. The data is
    // stable around both edges of the clock.
    uint32_t address = address_pins(flash);
    uint32_t enabled = address | pin(SPI_COL_EN_PIN);
    next_word = write_step(next_word, address, timing.enable);
    next_word = write_step(next_word, enabled, timing.enable);
    for(int ibit=7; ibit>=0; --ibit) {
        uint32_t data = ((flash.delay >> ibit) & 1) ? pin(SPI_DOUT_PIN) : 0;
        next_word = write_step(next_word, enabled | data, timing.setup);
        next_word = write_step(next_word, enabled | data | pin(SPI_CLK_PIN), timing.high);
        next_word = write_step(next_word, enabled | data, timing.hold);
    }
    next_word = write_step(next_word, enabled, timing.enable);
    next_word = write_step(next_word, address, timing.enable);
    return next_word;
}

uint32_t* write_delay_program(uint32_t* next_word, int row, int col, int delay,
    uint32_t clock_hz)
{
    const PixelFlash flash = { uint8_t(row), uint8_t(col), 0, uint8_t(delay) };
    return write_delay_program(next_word, flash,
        SerialTiming(board::event_timings().spi_clock_khz, clock_hz));
}

void EventSequenceBuilder::program_delay(const PixelFlash& flash)
{
    next_word_ = write_delay_program(next_word_, flash, serial_);
    elapsed_ += serial_.total();
    delays_[16*flash.row + flash.col] = flash.delay;
}

size_t EventSequenceBuilder::append(Event& event, uint32_t* buffer)
{
    next_word_ = buffer;
    elapsed_ = 0;

    // Charge first any pixels for which the DAC already has the correct value
    if(event.flashes.size() > 1) {
        std::partition(event.flashes.begin(), event.flashes.end(),
            [this](const PixelFlash& flash) { return flash.intensity == main_dac_; });
    }

    // Setup, recording when everything will be ready
    uint64_t ready = 0;
    if(not event.flashes.empty() and event.flashes.front().intensity != main_dac_) {
        write_dac(0, event.flashes.front().intensity);
        ready = elapsed_ + dac_settle_;
    }
    for(const auto& flash : event.flashes) {
        if(flash.delay != delays_[16*flash.row + flash.col]) {
            program_delay(flash);
            ready = std::max(ready, elapsed_ + delay_settle_);
        }
    }

    // Wait, allowing for the time to charge the pixels
    uint64_t charge_time = 0;
    int intensity = main_dac_;
    for(const auto& flash : event.flashes) {
        if(flash.intensity != intensity) {
            charge_time += DAC_STEPS*dac_step_ + dac_settle_;
            intensity = flash.intensity;
        }
        charge_time += address_ + charge_ + disconnect_;
    }
    uint64_t other_time = recover_ + elapsed_ + charge_time + trigger_;
    uint64_t wait = event.interval > other_time ? event.interval - other_time : 0;
    if(ready > elapsed_) {
        wait = std::max(wait, ready - elapsed_);
    }
    step(0, std::max(wait, uint64_t(STEP_OVERHEAD)));

    // Charge
    for(const auto& flash : event.flashes) {
        uint32_t address = address_pins(flash);
        if(flash.intensity != main_dac_) {
            write_dac(address, flash.intensity);
            step(address, dac_settle_);
        }
        step(address, address_);
        step(address | pin(DAC_EN_PIN), charge_);
        step(address, disconnect_);
    }

    step(pin(TRIG_PIN), trigger_);
    step(0, recover_);
    return next_word_ - buffer;
}

void EventSequenceGenerator::start(uint32_t clock_hz)
{
    builder_ = EventSequenceBuilder(clock_hz);
    builder_.reset(initial_main_dac(), initial_delay());
    event_.flashes.reserve(generator_->max_flashes());
    has_event_ = false;
}

size_t EventSequenceGenerator::fill(uint32_t* buffer, size_t max_words,
    uint64_t max_duration, uint32_t& num_triggers)
{
    // There must be space for at least one event
    const size_t max_event_words = builder_.max_words(generator_->max_flashes());
    size_t num_words = 0;
    uint64_t duration = 0;
    num_triggers = 0;
    num_marked_ = 0;
    while(num_words + max_event_words <= max_words and duration < max_duration) {
        if(not has_event_) {
            event_.marked = false;
            generator_->generate(event_);
            has_event_ = true;
        }
        if(event_.interval > max_duration) {
            // Do part of a long wait separately, so that no buffer lasts for much longer
            // than requested. This is possible since nothing is charged between events.
            const uint64_t wait = std::min(event_.interval - max_duration/2,
                max_duration - duration);
            num_words = write_step(buffer + num_words, 0, wait) - buffer;
            duration += wait;
            event_.interval -= wait;
            continue;
        }
        num_words += builder_.append(event_, buffer + num_words);
        duration += event_.interval;
        ++num_triggers;
        num_marked_ += event_.marked;
        has_event_ = false;
    }
    return num_words;
}
