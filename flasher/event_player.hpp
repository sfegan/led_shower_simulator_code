#pragma once

#include <cstddef>
#include <cstdint>

// Play sequences of steps (see EventSequenceBuilder) on the pins of the board, with
// the PIO fed by DMA so that the timing does not depend on the CPU.
//
// Sequences are written into one of a number of buffers, each of which should have
// a whole number of events. If the next buffer is not ready in time then there is a
// gap between events, and playing restarts when it is.
//
// All functions must be called from the same core, other than those that give the
// numbers of events and gaps.
class EventPlayer {
public:
    static constexpr size_t BUFFER_WORDS = 1024;
    static constexpr unsigned NUM_BUFFERS = 4;

    static uint32_t clock_hz();

    void start(); // Take control of the pins, which must all be low
    void stop();  // Stop at once and give back control of the pins, all low

    uint32_t* get_free_buffer(); // Returns nullptr if there is none
    void play_buffer(size_t num_words, uint32_t num_events); // The one last returned
    void poll();  // Must be called regularly
    void idle();  // Wait for a short time

    uint32_t num_events() const { return num_events_; } // Counted once buffer is finished
    uint32_t num_gaps() const { return num_gaps_; }

private:
    volatile uint32_t num_events_ = 0;
    volatile uint32_t num_gaps_ = 0;
};
