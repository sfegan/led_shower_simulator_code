#include <pico/stdlib.h>
#include <pico/flash.h>
#include <pico/multicore.h>
#include <hardware/sync.h>

#include "board.hpp"
#include "build_date.hpp"
#include "event_dispatcher.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Limit on what is generated for each buffer, so that the number of events is
    // updated often. With several buffers core 1 still has plenty of time in hand.
    constexpr unsigned BUFFERS_PER_SECOND = 20;
}

void EventDispatcher::start(EventGenerator* generator, int scale_dac, int trim_dac)
{
    if(not is_running() and generator != nullptr) {
        event_sequence_generator_.set_event_generator(generator);
        start(&event_sequence_generator_, scale_dac, trim_dac);
    }
}

void EventDispatcher::start(SequenceGenerator* generator, int scale_dac, int trim_dac)
{
    if(is_running() or generator == nullptr) {
        return;
    }
    generator_ = generator;
    scale_dac_ = scale_dac;
    trim_dac_ = trim_dac;
    if(not core1_launched_) {
        core1_launched_ = true;
        multicore_launch_core1(core1_main);
    }
    __dmb(); // Core 1 must see everything above before the change in state
    state_ = STATE_START;
}

void EventDispatcher::stop()
{
    while(state_ == STATE_START) {
        sleep_us(100);
    }
    if(state_ == STATE_RUNNING) {
        state_ = STATE_STOP;
    }
    while(state_ != STATE_IDLE) {
        sleep_us(100);
    }
}

void EventDispatcher::core1_main()
{
    // Allow core 0 to pause this core while it writes to the flash
    flash_safe_execute_core_init();

    EventDispatcher& dispatcher = instance();
    while(true) {
        if(dispatcher.state_ == STATE_START) {
            __dmb();
            dispatcher.run();
            __dmb();
            dispatcher.state_ = STATE_IDLE;
        }
        busy_wait_us_32(1000);
    }
}

void EventDispatcher::run()
{
    board::outputs_off();
    board::pulse_trigger(); // Discharge any pixels that are charged
    board::write_all_dacs(generator_->initial_main_dac(), scale_dac_, trim_dac_);
    board::select_dac(board::DAC::MAIN);
    board::program_all_delays(generator_->initial_delay());
    board::wait_us(board::event_timings().delay_settle/1000 + 1);
    board::all_low();

    const uint32_t clock_hz = EventPlayer::clock_hz();
    generator_->start(clock_hz);

    player_.start(generator_->extra_pins());
    state_ = STATE_RUNNING;
    while(state_ == STATE_RUNNING) {
        player_.poll();
        uint32_t* buffer = player_.get_free_buffer();
        if(buffer == nullptr) {
            player_.idle();
            continue;
        }
        uint32_t num_triggers = 0;
        size_t num_words = generator_->fill(buffer, EventPlayer::BUFFER_WORDS,
            clock_hz/BUFFERS_PER_SECOND, num_triggers);
        player_.play_buffer(num_words, num_triggers, generator_->num_marked());
    }
    player_.finish();
    player_.stop();

    board::wait_us(1);
    board::pulse_trigger();
    board::write_dac(board::DAC::MAIN, 0);
}
