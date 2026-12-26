#include <algorithm>

#include "build_date.hpp"
#include "event_sequence.hpp"
#include "flasher.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Durations in ns. Those marked * are estimates, to be checked on the board

    // DAC: setup and hold of up to 50ns, twice in each write
    constexpr uint32_t DAC_STEP_NS     = 100;
    constexpr uint32_t DAC_SETTLE_NS   = 2000;  // * DAC (100ns) and two op-amps

    // DS1124: 50ns minimum for clock and enable, 10MHz maximum clock frequency
    constexpr uint32_t SERIAL_STEP_NS  = 64;
    constexpr uint32_t DELAY_SETTLE_NS = 50000;

    constexpr uint32_t ADDRESS_NS      = 100;   // Decoders and level shifters
    constexpr uint32_t CHARGE_NS       = 1000;  // * Drivers turn on in 0.3us, then charge
    constexpr uint32_t DISCONNECT_NS   = 600;   // * Drivers turn off in 0.3 to 0.5us

    // DS1124 needs at least 40ns, and pixels take about 100ns to discharge fully
    constexpr uint32_t TRIGGER_NS      = 200;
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

EventSequenceBuilder::EventSequenceBuilder(uint32_t clock_hz):
    clock_hz_(clock_hz),
    dac_step_(cycles(DAC_STEP_NS)),
    dac_settle_(cycles(DAC_SETTLE_NS)),
    serial_step_(cycles(SERIAL_STEP_NS)),
    delay_settle_(cycles(DELAY_SETTLE_NS)),
    address_(cycles(ADDRESS_NS)),
    charge_(cycles(CHARGE_NS)),
    disconnect_(cycles(DISCONNECT_NS)),
    trigger_(cycles(TRIGGER_NS)),
    recover_(cycles(RECOVER_NS))
{
    delays_.fill(0);
}

uint32_t EventSequenceBuilder::cycles(uint32_t ns) const
{
    return (uint64_t(ns)*clock_hz_ + 999999999)/1000000000;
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

uint64_t EventSequenceBuilder::min_interval(unsigned num_flashes,
    bool intensities_change, bool delays_change) const
{
    uint64_t dac = intensities_change ? DAC_STEPS*dac_step_ : 0;
    uint64_t serial = delays_change ? num_flashes*SERIAL_STEPS*serial_step_ : 0;
    uint64_t settle = STEP_OVERHEAD;
    if(delays_change) {
        settle = delay_settle_;
    }
    if(intensities_change and dac_settle_ > serial) {
        settle = std::max(settle, dac_settle_ - serial);
    }
    uint64_t charge = num_flashes*uint64_t(address_ + charge_ + disconnect_);
    if(intensities_change and num_flashes > 1) {
        charge += (num_flashes - 1)*(dac + dac_settle_);
    }
    return recover_ + dac + serial + settle + charge + trigger_;
}

inline void EventSequenceBuilder::step(uint32_t pins, uint64_t cycles)
{
    elapsed_ += cycles;
    constexpr uint64_t MAX_CYCLES = 0xFFFFFFFF;
    while(cycles > MAX_CYCLES) {
        // Split so that the part remaining is never too short
        *next_word_++ = pins;
        *next_word_++ = MAX_CYCLES/2 - STEP_OVERHEAD;
        cycles -= MAX_CYCLES/2;
    }
    *next_word_++ = pins;
    *next_word_++ = std::max(uint32_t(cycles), STEP_OVERHEAD) - STEP_OVERHEAD;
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

void EventSequenceBuilder::program_delay(const PixelFlash& flash)
{
    // The address must only change while the clock and enable are low. The data is
    // stable around both edges of the clock.
    uint32_t address = address_pins(flash);
    uint32_t enabled = address | pin(SPI_COL_EN_PIN);
    step(address, serial_step_);
    step(enabled, serial_step_);
    for(int ibit=7; ibit>=0; --ibit) {
        uint32_t data = ((flash.delay >> ibit) & 1) ? pin(SPI_DOUT_PIN) : 0;
        step(enabled | data, serial_step_);
        step(enabled | data | pin(SPI_CLK_PIN), serial_step_);
        step(enabled | data, serial_step_);
    }
    step(enabled, serial_step_);
    step(address, serial_step_);
    delays_[16*flash.row + flash.col] = flash.delay;
}

size_t EventSequenceBuilder::append(const Event& event, uint32_t* buffer)
{
    next_word_ = buffer;
    elapsed_ = 0;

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
