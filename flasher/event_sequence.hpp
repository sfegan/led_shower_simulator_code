#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "board.hpp"
#include "event.hpp"

// What must be done for each event, on which the minimum interval depends
struct EventCost {
    unsigned num_flashes = 1;
    bool dac_before = false;     // Change DAC before charging first pixel
    unsigned dac_between = 0;    // Number of changes to DAC between pixels
    unsigned num_delays = 0;     // Number of delay lines to be programmed
};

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

    explicit EventSequenceBuilder(uint32_t clock_hz,
        const board::EventTimings& timings = board::event_timings());

    // Set the present state of the board
    void reset(int main_dac, int delay);

    // Add event to buffer, returning number of words, at most max_words(). If the
    // interval is less than the minimum possible then it is increased. The pixels in
    // the event may be reordered, to charge first those needing no change to the DAC.
    size_t append(Event& event, uint32_t* buffer);
    static size_t max_words(unsigned num_flashes);

    // Shortest interval possible, in clock cycles
    uint64_t min_interval(const EventCost& cost) const;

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
