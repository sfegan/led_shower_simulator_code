#include <algorithm>
#include <cmath>

#include "build_date.hpp"
#include "charge_test_generator.hpp"
#include "flasher.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr double MAX_LOGGER_WIDTH = 0.01; // Seconds
}

uint32_t ChargeTestGenerator::extra_pins() const
{
    return settings_.logger_frequency > 0 ? (1U << SPARE_PIN) : 0;
}

void ChargeTestGenerator::start(uint32_t clock_hz)
{
    auto cycles = [clock_hz](double seconds) {
        return std::max(uint64_t(std::llround(seconds*clock_hz)), uint64_t(STEP_OVERHEAD)); };
    durations_[PHASE_WAIT] = cycles(settings_.wait_time_ms*1e-3);
    durations_[PHASE_CHARGE] = cycles(settings_.charge_time_us*1e-6);
    durations_[PHASE_HOLD] = cycles(settings_.hold_time_ms*1e-3);
    durations_[PHASE_TRIGGER] = cycles(settings_.trigger_time_us*1e-6);

    const uint32_t address = (uint32_t(settings_.row) << ROW_A_BASE_PIN)
        | (uint32_t(settings_.col) << COL_A_BASE_PIN);
    pins_[PHASE_WAIT] = address;
    pins_[PHASE_CHARGE] = address | (1U << DAC_EN_PIN);
    pins_[PHASE_HOLD] = address;
    pins_[PHASE_TRIGGER] = address | (1U << TRIG_PIN);

    logger_period_ = logger_width_ = 0;
    if(settings_.logger_frequency > 0) {
        logger_period_ = cycles(1/settings_.logger_frequency);
        logger_width_ = std::min(logger_period_/2, cycles(MAX_LOGGER_WIDTH));
    }

    phase_ = PHASE_WAIT;
    elapsed_ = logger_elapsed_ = 0;
}

size_t ChargeTestGenerator::fill(uint32_t* buffer, size_t max_words, uint64_t max_duration,
    uint32_t& num_triggers)
{
    uint32_t* next_word = buffer;
    uint64_t duration = 0;
    num_triggers = 0;

    // The last step must be one in which nothing is connected, as it would become longer
    // if the next buffer were late. Keep enough space to reach the next such step.
    constexpr size_t RESERVED_WORDS = 8;
    bool can_finish = false;
    while(not can_finish
        or (next_word + RESERVED_WORDS <= buffer + max_words and duration < max_duration))
    {
        uint32_t pins = pins_[phase_];
        uint64_t remaining = durations_[phase_] - elapsed_;
        uint64_t cycles = remaining;
        can_finish = phase_ == PHASE_WAIT or phase_ == PHASE_HOLD;
        if(can_finish) {
            // Divide into parts so that long times do not have to be in one buffer
            cycles = std::min(cycles, max_duration);
        }
        if(phase_ == PHASE_HOLD and logger_period_ > 0) {
            // Up to next change of the logger pin
            bool high = logger_elapsed_ < logger_width_;
            cycles = std::min(cycles, (high ? logger_width_ : logger_period_) - logger_elapsed_);
            if(high) {
                pins |= 1U << SPARE_PIN;
            }
        }
        if(remaining - cycles < STEP_OVERHEAD) {
            cycles = remaining; // Too short for another step
        }

        next_word = write_step(next_word, pins, cycles);
        duration += cycles;
        elapsed_ += cycles;
        logger_elapsed_ += cycles;
        if(logger_elapsed_ >= logger_period_) {
            logger_elapsed_ = 0;
        }
        if(elapsed_ >= durations_[phase_]) {
            if(phase_ == PHASE_TRIGGER) {
                ++num_triggers;
            }
            phase_ = (phase_ + 1) % NUM_PHASES;
            elapsed_ = logger_elapsed_ = 0;
        }
    }
    return next_word - buffer;
}
