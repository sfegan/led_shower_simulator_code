#include <algorithm>

#include "event_player.hpp"

#include "board.hpp"
#include "gpio_emulator.hpp"
#include "pico_emulator.hpp"
#include "sequence.hpp"

// Version of EventPlayer for the emulator. Steps are played in batches each time
// that poll() is called. The time given to the board model, and so to the log, is
// that at which the PIO would play each step, which is close to the real time
// unless the rate is too high for the emulator. Gaps are not emulated.

namespace {
    struct Buffer {
        uint32_t words[EventPlayer::BUFFER_WORDS];
        size_t num_words;
        uint32_t num_events;
        uint32_t num_marked;
    };

    Buffer buffers[EventPlayer::NUM_BUFFERS];
    uint32_t published;
    uint32_t completed;
    size_t next_word;
    double next_time;  // Seconds
}

uint32_t EventPlayer::clock_hz()
{
    return 150000000; // Pico 2
}

void EventPlayer::start(uint32_t extra_pins)
{
    pins_ = board::control_pins() | extra_pins;
    published = completed = 0;
    next_word = 0;
    next_time = get_absolute_time()*1e-6;
    num_events_ = 0;
    num_marked_ = 0;
    num_gaps_ = 0;
}

void EventPlayer::finish()
{
    published = std::min(published, completed + 2);
    while(completed != published) {
        poll();
        idle();
    }
}

void EventPlayer::stop()
{
    gpio_put_masked(pins_, 0);
}

uint32_t* EventPlayer::get_free_buffer()
{
    return (published - completed < NUM_BUFFERS) ? buffers[published % NUM_BUFFERS].words : nullptr;
}

void EventPlayer::play_buffer(size_t num_words, uint32_t num_events, uint32_t num_marked)
{
    buffers[published % NUM_BUFFERS].num_words = num_words;
    buffers[published % NUM_BUFFERS].num_events = num_events;
    buffers[published % NUM_BUFFERS].num_marked = num_marked;
    ++published;
}

void EventPlayer::poll()
{
    double now = get_absolute_time()*1e-6;
    if(now - next_time > 0.1) {
        next_time = now; // Too slow, so do not try to catch up
    }
    while(completed != published and next_time <= now) {
        Buffer& buffer = buffers[completed % NUM_BUFFERS];
        gpio_put_at_time(pins_, buffer.words[next_word], next_time);
        next_time += (double(buffer.words[next_word+1])
            + STEP_OVERHEAD)/clock_hz();
        next_word += 2;
        if(next_word >= buffer.num_words) {
            num_events_ = num_events_ + buffer.num_events;
            num_marked_ = num_marked_ + buffer.num_marked;
            next_word = 0;
            ++completed;
        }
    }
}

void EventPlayer::idle()
{
    sleep_us(1000);
}
