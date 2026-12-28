#pragma once

#include <vector>

#include "sequence.hpp"

struct BurstSettings {
    int row = 0;
    int col = 0;
    int intensity = 154;            // MAIN DAC, 6V with maximum SCALE
    float trigger_time_ns = 60;
    int num_pulses = 0;             // Zero to continue until stopped
};

// Trigger a pixel periodically while leaving it connected to VDIST, so that it charges
// again between triggers. This is much faster than connecting it for each event.
class BurstGenerator: public SequenceGenerator {
public:
    // Number of clock cycles between pulses, which is constant
    static uint32_t period(double frequency, uint32_t clock_hz);
    static uint32_t min_period(const BurstSettings& settings, uint32_t clock_hz);

    void configure(const BurstSettings& settings, double frequency);

    void start(uint32_t clock_hz) final;
    size_t fill(uint32_t* buffer, size_t max_words, uint64_t max_duration,
        uint32_t& num_triggers) final;
    int initial_main_dac() const final { return settings_.intensity; }

private:
    BurstSettings settings_;
    double frequency_ = 1000;

    // In clock cycles
    uint32_t trigger_ = 0;
    uint32_t recharge_ = 0;
    uint32_t connect_ = 0;
    uint32_t disconnect_ = 0;

    uint32_t connected_pins_ = 0;
    bool connected_ = false;
    uint32_t num_left_ = 0;

    // Buffers that contain only pulses, so can be played again as they are
    struct ReadyBuffer {
        const uint32_t* buffer;
        uint32_t num_pulses;
    };
    std::vector<ReadyBuffer> ready_buffers_;
};
