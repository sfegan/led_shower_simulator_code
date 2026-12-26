#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "event.hpp"

// Convert events into sequences of steps to be played by the PIO. Each step is two
// words: the state of all the GPIO pins, and the number of clock cycles for which
// to hold it, less STEP_OVERHEAD.
//
// The sequence for an event starts when the trigger of the previous one has ended:
//   1. Set the DAC and program delay lines, if they must change
//   2. Wait, so that the trigger comes at the correct time. The DAC and delay lines
//      settle in this time, and nothing is charged, so there is no leakage
//   3. Charge each of the pixels
//   4. Trigger
// All of the lines are low at the end, so it is safe to stop between events.
class EventSequenceBuilder {
public:
    static constexpr uint32_t STEP_OVERHEAD = 4; // Clock cycles, see event_player.pio

    explicit EventSequenceBuilder(uint32_t clock_hz);

    // Set the present state of the board
    void reset(int main_dac, int delay);

    // Add event to buffer, returning number of words, at most max_words(). If the
    // interval is less than the minimum possible then it is increased.
    size_t append(const Event& event, uint32_t* buffer);
    static size_t max_words(unsigned num_flashes);

    // Shortest interval, in clock cycles, that is always possible for events with
    // given number of pixels, if their intensities and delays change or not
    uint64_t min_interval(unsigned num_flashes, bool intensities_change,
        bool delays_change) const;

private:
    void step(uint32_t pins, uint64_t cycles);
    void write_dac(uint32_t pins, int value);
    void program_delay(const PixelFlash& flash);
    uint32_t cycles(uint32_t ns) const;

    uint32_t clock_hz_;

    // Durations in clock cycles
    uint32_t dac_step_;
    uint32_t dac_settle_;
    uint32_t serial_step_;
    uint32_t delay_settle_;
    uint32_t address_;
    uint32_t charge_;
    uint32_t disconnect_;
    uint32_t trigger_;
    uint32_t recover_;

    // State of the board
    int main_dac_ = -1;
    std::array<uint8_t, 256> delays_;

    // Progress of append()
    uint32_t* next_word_ = nullptr;
    uint64_t elapsed_ = 0;
};
