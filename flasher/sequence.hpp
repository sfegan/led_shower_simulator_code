#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

// Sequences played by the PIO consist of steps, each of which is two words: the state
// of all the GPIO pins, and the number of clock cycles for which to hold it, less
// STEP_OVERHEAD.

constexpr uint32_t STEP_OVERHEAD = 4; // Clock cycles, see event_player.pio

// Rounded up, so that the time is never shorter than requested
inline uint32_t ns_to_cycles(uint32_t ns, uint32_t clock_hz)
{
    return (uint64_t(ns)*clock_hz + 999999999)/1000000000;
}

// Write a step at the given position, and return the position following it. Those
// longer than 2^32 cycles (about 30s) are split into several.
inline uint32_t* write_step(uint32_t* next_word, uint32_t pins, uint64_t cycles)
{
    constexpr uint64_t MAX_CYCLES = 0xFFFFFFFF;
    while(cycles > MAX_CYCLES) {
        // Split so that the part remaining is never too short
        *next_word++ = pins;
        *next_word++ = MAX_CYCLES/2 - STEP_OVERHEAD;
        cycles -= MAX_CYCLES/2;
    }
    *next_word++ = pins;
    *next_word++ = std::max(uint32_t(cycles), STEP_OVERHEAD) - STEP_OVERHEAD;
    return next_word;
}

// Source of sequences. While running it is used only by core 1, so its settings must
// not be changed.
class SequenceGenerator {
public:
    virtual ~SequenceGenerator() { }

    // Called once before starting
    virtual void start(uint32_t clock_hz) = 0;

    // Write some steps, of about max_duration clock cycles in total or less if there
    // is no more space. Returns the number of words, which must not be zero, and sets
    // the number of triggers they contain. If the next call is late then the pins stay
    // as they are in the last step, so this should be a safe state.
    virtual size_t fill(uint32_t* buffer, size_t max_words, uint64_t max_duration,
        uint32_t& num_triggers) = 0;

    // Number of the triggers from the last call that are of a special type, if any
    virtual uint32_t num_marked() const { return 0; }

    // State of the board that is needed before starting
    virtual int initial_main_dac() const { return 0; }
    virtual uint8_t initial_delay() const { return 0; }

    // Pins used in addition to those that control the board
    virtual uint32_t extra_pins() const { return 0; }
};
