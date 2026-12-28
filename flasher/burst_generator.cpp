#include <algorithm>
#include <cmath>

#include "build_date.hpp"
#include "flasher.hpp"
#include "burst_generator.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Shortest time allowed between pulses. By simulation flashes have about half of
    // their full size at 200ns, and are almost constant above 500ns.
    constexpr double MIN_PERIOD   = 200e-9;
    constexpr double MIN_RECHARGE = 100e-9;

    constexpr double CONNECT_TIME    = 10e-6;   // Before first pulse
    constexpr double DISCONNECT_TIME = 1e-6;    // Drivers take 0.3 to 0.5us to turn off

    uint32_t cycles(double seconds, uint32_t clock_hz)
    {
        return std::max(uint32_t(std::lround(seconds*clock_hz)), STEP_OVERHEAD);
    }
}

uint32_t BurstGenerator::period(double frequency, uint32_t clock_hz)
{
    return std::llround(clock_hz/frequency);
}

uint32_t BurstGenerator::min_period(const BurstSettings& settings, uint32_t clock_hz)
{
    return std::max(cycles(MIN_PERIOD, clock_hz),
        cycles(settings.trigger_time_ns*1e-9, clock_hz) + cycles(MIN_RECHARGE, clock_hz));
}

void BurstGenerator::configure(const BurstSettings& settings, double frequency)
{
    settings_ = settings;
    frequency_ = frequency;
}

void BurstGenerator::start(uint32_t clock_hz)
{
    trigger_ = cycles(settings_.trigger_time_ns*1e-9, clock_hz);
    recharge_ = std::max(period(frequency_, clock_hz), min_period(settings_, clock_hz)) - trigger_;
    connect_ = cycles(CONNECT_TIME, clock_hz);
    disconnect_ = cycles(DISCONNECT_TIME, clock_hz);
    connected_pins_ = (uint32_t(settings_.row) << ROW_A_BASE_PIN)
        | (uint32_t(settings_.col) << COL_A_BASE_PIN) | (1U << DAC_EN_PIN);
    connected_ = false;
    num_left_ = settings_.num_pulses;
}

size_t BurstGenerator::fill(uint32_t* buffer, size_t max_words, uint64_t max_duration,
    uint32_t& num_triggers)
{
    constexpr uint32_t TRIGGER = 1U << TRIG_PIN;
    constexpr uint32_t CONNECT = 1U << DAC_EN_PIN;
    const bool continuous = settings_.num_pulses == 0;
    num_triggers = 0;

    if(not continuous and num_left_ == 0) {
        return write_step(buffer, 0, max_duration) - buffer; // Finished, wait until stopped
    }

    uint32_t* next_word = buffer;
    if(not connected_) {
        next_word = write_step(next_word, connected_pins_ & ~CONNECT, connect_);
        next_word = write_step(next_word, connected_pins_, connect_);
        connected_ = true;
    }

    // All pulses are the same, other than the last. Keep space for that.
    constexpr size_t LAST_PULSE_WORDS = 6;
    uint32_t n = (buffer + max_words - next_word - LAST_PULSE_WORDS)/4;
    n = std::min(uint64_t(n), max_duration/(uint64_t(trigger_) + recharge_) + 1);
    if(not continuous) {
        n = std::min(n, num_left_ - 1);
    }
    for(uint32_t i=0; i<n; ++i) {
        *next_word++ = connected_pins_ | TRIGGER;
        *next_word++ = trigger_ - STEP_OVERHEAD;
        *next_word++ = connected_pins_;
        *next_word++ = recharge_ - STEP_OVERHEAD;
    }
    num_triggers = n;

    if(not continuous) {
        num_left_ -= n;
        if(num_left_ == 1) {
            // Disconnect the pixel during the last trigger, so that it is left without
            // any charge. Otherwise there would be another flash when discharging it.
            const uint32_t pins = connected_pins_ & ~CONNECT;
            next_word = write_step(next_word, pins | TRIGGER, trigger_ + disconnect_);
            next_word = write_step(next_word, pins, connect_);
            num_left_ = 0;
            ++num_triggers;
        }
    }
    return next_word - buffer;
}
