#pragma once

#include "sequence.hpp"

struct ChargeTestSettings {
    int row = 0;
    int col = 0;
    int intensity = 128;            // MAIN DAC
    float charge_time_us = 1;
    float hold_time_ms = 10;
    float trigger_time_us = 0.2;
    float wait_time_ms = 100;       // Between trigger and next charge
    float logger_frequency = 0;     // Hz, zero for no pulses
};

// Repeatedly charge a pixel, hold it for a time with nothing connected, and then
// trigger it. Pulses can be sent to a data logger while it is held, the first of them
// at the start.
class ChargeTestGenerator: public SequenceGenerator {
public:
    void configure(const ChargeTestSettings& settings) { settings_ = settings; }

    void start(uint32_t clock_hz) final;
    size_t fill(uint32_t* buffer, size_t max_words, uint64_t max_duration,
        uint32_t& num_triggers) final;
    int initial_main_dac() const final { return settings_.intensity; }
    uint32_t extra_pins() const final;

private:
    enum Phase { PHASE_WAIT, PHASE_CHARGE, PHASE_HOLD, PHASE_TRIGGER, NUM_PHASES };

    ChargeTestSettings settings_;

    // In clock cycles
    uint64_t durations_[NUM_PHASES];
    uint32_t pins_[NUM_PHASES];
    uint64_t logger_period_ = 0;
    uint64_t logger_width_ = 0;

    int phase_ = PHASE_WAIT;
    uint64_t elapsed_ = 0;          // Since start of phase
    uint64_t logger_elapsed_ = 0;   // Since start of logger pulse
};
