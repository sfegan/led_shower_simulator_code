#pragma once

#include <cstdint>

#include "event.hpp"
#include "event_player.hpp"
#include "event_sequence.hpp"

// Generate events, or other sequences, on core 1 and play them on the board. Core 0 starts and stops
// this, and must not use the board, or change the generator, in between.
class EventDispatcher {
public:
    static EventDispatcher& instance() {
        static EventDispatcher the_singleton;
        return the_singleton;
    }

    void start(EventGenerator* generator, int scale_dac, int trim_dac);
    void start(SequenceGenerator* generator, int scale_dac, int trim_dac);
    // Returns once events have stopped, which takes up to about 0.2s, and all pixels are
    // discharged. The numbers of events are then exact.
    void stop();

    bool is_running() const { return state_ != STATE_IDLE; }
    bool is_core1_running() const { return core1_launched_; }

    // Until core 1 has started the player still has the numbers from the previous time
    uint32_t num_events() const { return is_starting() ? 0 : player_.num_events(); }
    uint32_t num_marked() const { return is_starting() ? 0 : player_.num_marked(); }
    uint32_t num_gaps() const { return is_starting() ? 0 : player_.num_gaps(); }

private:
    EventDispatcher() { }
    EventDispatcher(const EventDispatcher&) = delete;
    EventDispatcher& operator=(const EventDispatcher&) = delete;

    enum State { STATE_IDLE, STATE_START, STATE_RUNNING, STATE_STOP };

    bool is_starting() const { return state_ == STATE_START; }
    static void core1_main();
    void run();

    // Written by core 0 only when idle or running, and by core 1 only when not
    volatile State state_ = STATE_IDLE;

    bool core1_launched_ = false;
    EventSequenceGenerator event_sequence_generator_;
    SequenceGenerator* generator_ = nullptr;
    int scale_dac_ = 0;
    int trim_dac_ = 0;
    EventPlayer player_;
};
