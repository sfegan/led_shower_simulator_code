#include <algorithm>

#include <pico/stdlib.h>
#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/pio.h>
#include <hardware/sync.h>

#include "board.hpp"
#include "build_date.hpp"
#include "event_player.hpp"
#include "flasher.hpp"
#include "event_player.pio.h"

// Three DMA channels are used:
//   data    : copies a buffer to the PIO, then starts "count"
//   count   : copies the size of the next buffer to "data", then starts "address"
//   address : copies the address of the next buffer to "data", which starts it
// The sizes and addresses come from two circular lists. If the next buffer is not
// ready its address is zero, which does not start "data", so everything stops.
//
// Entries are numbered from zero, without wrapping, below. There are always some
// that are zero, since the lists are longer than the number of buffers.

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr unsigned LIST_BITS = 3;
    constexpr unsigned LIST_SIZE = 1U << LIST_BITS;
    constexpr unsigned RING_BITS = LIST_BITS + 2; // In bytes
    static_assert(EventPlayer::NUM_BUFFERS + 1 < LIST_SIZE);

    uint32_t buffers[EventPlayer::NUM_BUFFERS][EventPlayer::BUFFER_WORDS];
    uint32_t buffer_events[EventPlayer::NUM_BUFFERS];
    uint32_t buffer_marked[EventPlayer::NUM_BUFFERS];

    // Alignment is needed for the DMA to wrap around
    alignas(4*LIST_SIZE) volatile uint32_t counts[LIST_SIZE];
    alignas(4*LIST_SIZE) volatile uint32_t addresses[LIST_SIZE];

    PIO pio = pio0;
    bool initialised = false;
    uint sm;
    uint program_offset;
    uint data_channel;
    uint count_channel;
    uint address_channel;

    bool started;        // DMA has been started
    uint32_t published;  // Number of entries written by us
    uint32_t fetched;    // Number of entries read by DMA, including one that is zero
    uint32_t completed;  // Number of entries that have been played

    void update_fetched()
    {
        uint32_t offset = dma_hw->ch[address_channel].read_addr
            - uint32_t(uintptr_t(addresses));
        fetched += (offset/4 - fetched) % LIST_SIZE;
    }

    bool is_dma_busy()
    {
        return dma_channel_is_busy(data_channel) or dma_channel_is_busy(count_channel)
            or dma_channel_is_busy(address_channel);
    }

    bool is_dma_stopped()
    {
        // Channels start each other in well under 1us, so if none is busy for
        // longer than that then they have stopped
        if(is_dma_busy()) {
            return false;
        }
        uint32_t old_fetched = fetched;
        busy_wait_us_32(2);
        update_fetched();
        return fetched == old_fetched and not is_dma_busy();
    }

    void start_dma(uint32_t entry)
    {
        uint32_t i = entry % LIST_SIZE;
        dma_channel_set_read_addr(count_channel, &counts[i], false);
        dma_channel_set_read_addr(address_channel, &addresses[i], false);
        fetched = entry;
        dma_channel_start(count_channel);
    }
}

uint32_t EventPlayer::clock_hz()
{
    return clock_get_hz(clk_sys);
}

void EventPlayer::start(uint32_t extra_pins)
{
    if(not initialised) {
        program_offset = pio_add_program(pio, &event_player_program);
        sm = pio_claim_unused_sm(pio, true);
        data_channel = dma_claim_unused_channel(true);
        count_channel = dma_claim_unused_channel(true);
        address_channel = dma_claim_unused_channel(true);
        initialised = true;
    }

    std::fill(std::begin(counts), std::end(counts), 0);
    std::fill(std::begin(addresses), std::end(addresses), 0);
    started = false;
    published = fetched = completed = 0;
    num_events_ = 0;
    num_marked_ = 0;
    num_gaps_ = 0;

    // PIO: all of the GPIOs are written to, but it only controls those given to it
    pins_ = board::control_pins() | extra_pins;
    const uint32_t pins = pins_;
    pio_sm_config config = event_player_program_get_default_config(program_offset);
    sm_config_set_out_pins(&config, 0, 32);
    sm_config_set_out_shift(&config, true, true, 32);
    sm_config_set_fifo_join(&config, PIO_FIFO_JOIN_TX);
    pio_sm_init(pio, sm, program_offset, &config);
    pio_sm_set_pins_with_mask(pio, sm, 0, pins);
    pio_sm_set_pindirs_with_mask(pio, sm, pins, pins);
    for(uint pin=0; pin<32; ++pin) {
        if((pins >> pin) & 1) {
            pio_gpio_init(pio, pin);
        }
    }
    pio_sm_set_enabled(pio, sm, true);

    dma_channel_config data = dma_channel_get_default_config(data_channel);
    channel_config_set_dreq(&data, pio_get_dreq(pio, sm, true));
    channel_config_set_chain_to(&data, count_channel);
    dma_channel_configure(data_channel, &data, &pio->txf[sm], nullptr, 0, false);

    dma_channel_config count = dma_channel_get_default_config(count_channel);
    channel_config_set_ring(&count, false, RING_BITS);
    channel_config_set_chain_to(&count, address_channel);
    dma_channel_configure(count_channel, &count,
        &dma_hw->ch[data_channel].transfer_count, counts, 1, false);

    dma_channel_config address = dma_channel_get_default_config(address_channel);
    channel_config_set_ring(&address, false, RING_BITS);
    dma_channel_configure(address_channel, &address,
        &dma_hw->ch[data_channel].al3_read_addr_trig, addresses, 1, false);
}

void EventPlayer::stop()
{
    // Disable channels first so that they cannot start each other
    uint32_t mask = (1U << data_channel) | (1U << count_channel) | (1U << address_channel);
    for(uint channel : { data_channel, count_channel, address_channel }) {
        hw_clear_bits(&dma_hw->ch[channel].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    }
    dma_hw->abort = mask;
    while(is_dma_busy()) {
        tight_loop_contents();
    }
    pio_sm_set_enabled(pio, sm, false);
    pio_sm_clear_fifos(pio, sm);

    // Disconnect pixel before changing any other pins. Those that are not used to
    // control the board become inputs again.
    const uint32_t pins = pins_;
    gpio_clr_mask(pins);
    gpio_set_function(DAC_EN_PIN, GPIO_FUNC_SIO);
    busy_wait_us_32(2);
    for(uint pin=0; pin<32; ++pin) {
        if((pins >> pin) & 1) {
            gpio_set_function(pin, GPIO_FUNC_SIO);
        }
    }
}

uint32_t* EventPlayer::get_free_buffer()
{
    return (published - completed < NUM_BUFFERS) ? buffers[published % NUM_BUFFERS] : nullptr;
}

void EventPlayer::play_buffer(size_t num_words, uint32_t num_events, uint32_t num_marked)
{
    uint32_t* buffer = buffers[published % NUM_BUFFERS];
    buffer_events[published % NUM_BUFFERS] = num_events;
    buffer_marked[published % NUM_BUFFERS] = num_marked;
    counts[published % LIST_SIZE] = num_words;
    __dmb();
    // The DMA reads the count and then the address, so allow time between writing
    // them to be sure that it cannot get the old count with the new address
    busy_wait_us_32(2);
    addresses[published % LIST_SIZE] = uint32_t(uintptr_t(buffer));
    __dmb();
    ++published;
}

void EventPlayer::count_completed()
{
    update_fetched();
    while(completed + 1 < fetched) {
        // DMA has gone on to the next entry, so this one is finished
        num_events_ = num_events_ + buffer_events[completed % NUM_BUFFERS];
        num_marked_ = num_marked_ + buffer_marked[completed % NUM_BUFFERS];
        addresses[completed % LIST_SIZE] = 0;
        ++completed;
    }
}

void EventPlayer::finish()
{
    if(not started) {
        return;
    }

    // Remove all entries except for the next, since the DMA might be about to read that.
    // It then stops at the first that is zero.
    update_fetched();
    for(uint32_t entry = fetched + 1; entry < published; ++entry) {
        addresses[entry % LIST_SIZE] = 0;
    }
    __dmb();
    while(not is_dma_stopped()) {
        tight_loop_contents();
    }
    count_completed();

    // Wait until the PIO has used all that it was sent
    const uint32_t stall_mask = 1U << (PIO_FDEBUG_TXSTALL_LSB + sm);
    pio->fdebug = stall_mask; // Clear it
    while(not (pio->fdebug & stall_mask)) {
        tight_loop_contents();
    }
}

void EventPlayer::poll()
{
    if(not started) {
        if(published == NUM_BUFFERS) {
            started = true;
            start_dma(0);
        }
        return;
    }

    count_completed();

    // If stopped then the last entry fetched was zero. Restart if it is now ready.
    if(published >= fetched and fetched > 0 and is_dma_stopped() and published >= fetched) {
        num_gaps_ = num_gaps_ + 1;
        start_dma(fetched - 1);
    }
}

void EventPlayer::idle()
{
    busy_wait_us_32(5);
}
