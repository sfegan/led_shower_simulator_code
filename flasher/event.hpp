#pragma once

#include <cstdint>
#include <vector>

// An event is a set of pixels that flash following a single trigger
struct PixelFlash {
    uint8_t row;
    uint8_t col;
    uint8_t intensity;  // Value of MAIN DAC
    uint8_t delay;      // Value for delay line, in steps of 0.25ns
};

struct Event {
    uint64_t interval;  // From previous trigger to this one, in clock cycles
    std::vector<PixelFlash> flashes;
    bool marked = false; // To count events of one type separately, does nothing else
};

// Source of events. While events are being dispatched the generator is used only
// by core 1, so its settings must not be changed.
class EventGenerator {
public:
    virtual ~EventGenerator() { }

    // Fill in the next event. Called continuously so should be fast.
    virtual void generate(Event& event) = 0;

    // Maximum number of pixels in any event
    virtual unsigned max_flashes() const = 0;

    // Value to which all delay lines are set before the first event. A good choice
    // can avoid having to program them during the events.
    virtual uint8_t initial_delay() const { return 0; }
};
