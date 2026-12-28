#pragma once

#include <vector>

#include "sequence.hpp"

// Values are saved in flash so should not be changed
enum class HoldMode {
    FIXED       = 0,
    SCAN        = 1,  // From first to last time, once, in equal ratios
    INTERLEAVED = 2   // The same, with the first time repeated before each other one
};

struct ChargeTestSettings {
    int row = 0;
    int col = 0;
    int intensity = 128;            // MAIN DAC
    float charge_time_us = 1;
    HoldMode hold_mode = HoldMode::FIXED;
    float hold_time_ms = 1;         // If fixed, or first of scan
    float last_hold_time_ms = 1000; // Of scan
    int num_hold_times = 10;        // In scan
    int num_repeats = 100;          // Number of times for each step of scan
    float trigger_time_us = 0.2;
    float wait_time_ms = 100;       // Between trigger and next charge
    float logger_frequency = 0;     // Hz, zero for no pulses
};

// Repeatedly charge a pixel, hold it for a time with nothing connected, and then
// trigger it. Pulses can be sent to a data logger while it is held, the first of them
// at the start. The time can be scanned, to measure leakage, after which nothing more is
// done.
class ChargeTestGenerator: public SequenceGenerator {
public:
    void configure(const ChargeTestSettings& settings) { settings_ = settings; }

    void start(uint32_t clock_hz) final;
    size_t fill(uint32_t* buffer, size_t max_words, uint64_t max_duration,
        uint32_t& num_triggers) final;
    int initial_main_dac() const final { return settings_.intensity; }
    uint32_t extra_pins() const final;

    // Total number of times that the pixel is charged, zero if there is no limit
    static uint32_t num_cycles(const ChargeTestSettings& settings);

    // Hold time in the given cycle, counting from zero
    static double hold_time_ms(const ChargeTestSettings& settings, uint32_t cycle);

private:
    enum Phase { PHASE_WAIT, PHASE_CHARGE, PHASE_HOLD, PHASE_TRIGGER, NUM_PHASES };

    static int hold_index(const ChargeTestSettings& settings, uint32_t cycle);
    static double hold_time_ms_for_index(const ChargeTestSettings& settings, int index);

    ChargeTestSettings settings_;

    // In clock cycles
    std::vector<uint64_t> hold_durations_;
    uint64_t durations_[NUM_PHASES];
    uint32_t pins_[NUM_PHASES];
    uint64_t logger_period_ = 0;
    uint64_t logger_width_ = 0;

    uint32_t num_cycles_ = 0;       // Zero for no limit
    uint32_t cycle_ = 0;            // Present cycle
    int phase_ = PHASE_WAIT;
    uint64_t elapsed_ = 0;          // Since start of phase
    uint64_t logger_elapsed_ = 0;   // Since start of logger pulse
};
