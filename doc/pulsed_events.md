# How pulsed events work

This describes the code behind the pulsed modes: how an event goes from an idea, "flash
these pixels, 137 µs after the last trigger", to exact signals on the pins of the board.
It covers single and two LED events, cosmic rays and muons, burst pulse mode, and the
charge and hold test. The DC modes do not use any of this.

## In short

* **Core 0** runs the menus. It only starts and stops things, and shows the counts.
* **Core 1** decides what the events are, ahead of time, and writes them to memory as a list
  of steps: "set the pins like this, and hold them for N clock cycles".
* **DMA** copies the steps from memory to the PIO, without using either core.
* The **PIO** plays the steps. It sets the pins, counts N cycles, and takes the next step.

The cores only have to be fast enough on average. The timing of the signals comes from the
PIO alone, and is exact to one clock cycle (6.67 ns on the Pico 2).

```mermaid
flowchart TB
    subgraph C0["Core 0"]
        MENU["Menu<br/>settings, start and stop, counts"]
    end
    subgraph C1["Core 1: EventDispatcher::run()"]
        EG["EventGenerator<br/>which pixels, how bright, when"]
        SG["SequenceGenerator<br/>steps: pins and cycles"]
        EP["EventPlayer<br/>manages buffers and DMA"]
        EG -->|Event| SG
        SG -->|fills a buffer| EP
    end
    subgraph HW["Hardware, no CPU needed"]
        BUF[("4 buffers<br/>in memory")]
        DMA["DMA"]
        PIO["PIO"]
        BUF --> DMA
        DMA --> PIO
    end
    MENU -->|"start(), stop()"| C1
    EP -.->|numbers of events| MENU
    EP --> BUF
    PIO -->|"DAC, address, DAC_E, TRIG, SPI"| BOARD["Flasher board"]
```

## The parts

| Class | File | What it does | What it does not know about |
|---|---|---|---|
| `EventMenu` and those derived from it | `event_menu.*`, `*_menu.*` | Settings, starting and stopping | How events are made or played |
| `EventDispatcher` | `event_dispatcher.*` | Runs on core 1, passes buffers from the generator to the player | What is in them |
| `EventGenerator` | `event.hpp`, `*_generator.*` | Chooses the next event | Pins and timing of the board |
| `SequenceGenerator` | `sequence.hpp` | Fills buffers with steps | Buffers other than the present one, DMA |
| `EventSequenceGenerator` | `event_sequence.*` | A `SequenceGenerator` that takes events from an `EventGenerator` | Where the events come from |
| `EventSequenceBuilder` | `event_sequence.*` | Converts one event to steps. **Most of the timing of the board is here** | Everything else |
| `EventPlayer` | `event_player.*` | Buffers, DMA and PIO | What the steps mean |

There are two ways to make something new, depending on whether it can be described as a series
of separate events:

```mermaid
classDiagram
    class SequenceGenerator {
        <<interface>>
        start(clock_hz)
        fill(buffer, max_words, max_duration, num_triggers)
    }
    class EventGenerator {
        <<interface>>
        generate(event)
    }
    SequenceGenerator <|-- EventSequenceGenerator
    SequenceGenerator <|-- BurstGenerator
    SequenceGenerator <|-- ChargeTestGenerator
    EventGenerator <|-- SingleLEDGenerator
    EventGenerator <|-- TwoLEDGenerator
    EventGenerator <|-- MuonGenerator
    EventSequenceGenerator --> EventGenerator : asks for events
    EventSequenceGenerator --> EventSequenceBuilder : converts them
    EventDispatcher --> SequenceGenerator : asks for steps
    EventDispatcher --> EventPlayer : gives it buffers
```

* **An `EventGenerator`** is the easy way. It fills in an `Event`: the time since the previous
  trigger, and a list of pixels, each with its intensity and delay. Everything else is done for
  it. The dispatcher wraps it in an `EventSequenceGenerator`.
* **A `SequenceGenerator`** writes the steps itself, so can do anything with the pins. Burst
  mode needs this, since the pixel stays connected between triggers, as does the charge and hold
  test, since a pixel stays charged for a long time.

## From an event to steps

Each step is two 32-bit words:

| Word | Contents |
|---|---|
| 1 | State of the pins, one bit for each GPIO. All of those of the board are between 0 and 28, so are set together |
| 2 | Number of clock cycles to hold it for, less 4 |

The 4 cycles are those that the PIO program needs for each step, so this is also the shortest
step. `write_step()` does the subtraction, and splits steps that are longer than 2³² cycles.

`EventSequenceBuilder::append()` makes these steps for an event. This is for one pixel, with the
default times in the settings menu:

| Step | Pins | Time | When |
|---|---|---|---|
| 1. Set the DAC | data, `DAC_WR` | 0.3 µs | Only if the intensity has changed |
| 2. Program delay line | address, SPI | 1.8 µs | Only if the delay has changed |
| 3. **Wait** | all low | **whatever remains** | At least 2 µs after 1, and 50 µs after 2 |
| 4. Select pixel | address | 0.1 µs | For each pixel |
| 5. Charge it | address, `DAC_E` | 1.0 µs | For each pixel |
| 6. Disconnect it | address | 0.6 µs | For each pixel |
| 7. Trigger | `TRIG` | 0.1 µs | Once, for all pixels |
| 8. Recover | all low | 0.1 µs | Once |

If there are several pixels then steps 4 to 6 are repeated, and the DAC is set and settles before
each one that has a different intensity to the one before.

Some things to note:

* **The wait makes the interval exact.** It is the interval requested less the time of all the
  other steps, so the time from trigger to trigger is correct to one cycle. If the interval is
  too short to be possible then the event is late. Generators avoid this by asking
  `min_interval()`, with the cost of their events, how short the interval can be.
* **Slow things come before the wait**, so the DAC and delay lines settle while there is nothing
  else to do.
* **Charging comes after the wait**, so that pixels leak as little as possible.
* **Everything is low between events**, so if the next step is late then nothing bad happens.
* **The builder remembers the state of the board**, so it sets the DAC and delay lines only when
  they must change. Pixels that need no change to the DAC are charged first.

### An example

This is what is written to the buffer for a two LED event, with LED 2 a neighbor of LED 1:

* LED 1 is `H8`, with intensity 100 and no delay
* LED 2 is `H9`, with intensity 200 and a delay of 10 ns, or 40 steps of the delay line
* The trigger is 1 ms after the previous one

Before the event the DAC has some other value, and all delay lines are at zero. With the default
times on a Pico 2 there are 44 steps, so 88 words. Times are since the start of the previous trigger:

| Step | Word 1: pins | Word 2 | Lasts (µs) | Starts at (µs) | What happens |
|---|---|---|---|---|---|
| 0 | `0x00000064` | 11 | 0.1 | 0.2 | Put 100 on the DAC bus |
| 1 | `0x04000064` | 11 | 0.1 | 0.3 | `DAC_WR` on, so the DAC takes this value |
| 2 | `0x00000064` | 11 | 0.1 | 0.4 | `DAC_WR` off |
| 3 | `0x00008700` | 6 | 0.07 | 0.5 | Select `H9`, to program its delay line |
| 4 | `0x00108700` | 6 | 0.07 | 0.57 | Enable its delay line |
| 5 to 28 | various | 6 | 1.6 in all | 0.63 | Send the 8 bits of the value 40, with 3 steps for each |
| 29, 30 | `0x00108700`, `0x00008700` | 6 | 0.13 in all | 2.23 | Enable off, which stores the value |
| **31** | `0x00000000` | **148786** | **991.9** | 2.37 | **Wait**, while the DAC and delay line settle |
| 32 | `0x00007700` | 11 | 0.1 | 994.3 | Select `H8` |
| 33 | `0x00017700` | 146 | 1.0 | 994.4 | `DAC_E` on: **charge `H8`** |
| 34 | `0x00007700` | 86 | 0.6 | 995.4 | Disconnect it |
| 35 to 37 | `0x000087c8`, `0x040087c8`, `0x000087c8` | 11 | 0.3 in all | 996.0 | Set the DAC to 200, with `H9` selected |
| 38 | `0x00008700` | 296 | 2.0 | 996.3 | The DAC settles |
| 39 | `0x00008700` | 11 | 0.1 | 998.3 | `H9` is selected |
| 40 | `0x00018700` | 146 | 1.0 | 998.4 | `DAC_E` on: **charge `H9`** |
| 41 | `0x00008700` | 86 | 0.6 | 999.4 | Disconnect it |
| **42** | `0x00020000` | 11 | 0.1 | **1000.0** | **`TRIG` on: both pixels flash** |
| 43 | `0x00000000` | 11 | 0.1 | 1000.1 | `TRIG` off |

To read the words:

* In `0x00018700` the 7 is row `H`, and the 8 is column 9, as both count from zero. The 1 is
  `DAC_E`, on GPIO 16.
* A second word of 146 means 146 + 4 = 150 clock cycles of 6.67 ns, which is 1 µs.

And to note:

* The delay between the pixels does not appear in the timing of the steps. There is a single
  trigger, and it is the delay line of `H9` that makes it flash 10 ns after `H8`.
* The delay line of `H8` is not programmed, as it has the correct value already.
* If the DAC had been at 200 before the event then `H9` would have been charged first, and the DAC
  set only once.

## The PIO

The whole program is in `event_player.pio`:

```
out pins, 32       ; word 1: set the pins
nop                ; allow time to fetch the next word
out x, 32          ; word 2: load the counter
hold:
    jmp x-- hold   ; count down, one cycle each
```

It runs at the speed of the system clock, and takes words from its input queue, which holds 8,
or 4 steps. If the queue is empty it waits at the first instruction, with the pins as they were.

While events are running the PIO has control of the pins, and the functions in `board.hpp` have
no effect. `EventPlayer::start()` gives it control and `stop()` takes it back.

## The DMA

The DMA must give the PIO one buffer after another without a pause, and with no help from
core 1, which might be busy with a complicated event. But it must also stop safely if core 1 has
not finished the next buffer, rather than play an old one again.

There are four buffers of 4096 words. Core 1 writes to one while the others are waiting or being
played. Beside them are two short circular lists, `counts` and `addresses`, each with eight entries.
An entry gives the size and address of a buffer to be played, or **has an address of zero if it is
not ready**.

Three DMA channels are used, each of which starts the next. We label them as the "counts channel",
"address channel" and "data channel":

```mermaid
flowchart TB
    COUNTS[("counts")] -.-> B
    ADDR[("addresses")] -.-> C
    BUF[("buffer")] -.-> A
    A["Data channel<br/>copies a whole buffer to the PIO,<br/>as fast as the PIO takes it"]
    B["Counts channel<br/>copies one entry: the size<br/>of the next buffer"]
    C["Address channel<br/>copies one entry: the address<br/>of the next buffer"]
    A ==>|"finished"| B
    B ==>|"finished"| C
    C ==>|"address is not zero: starts"| A
    C -->|"address is zero"| STOP["Everything stops"]
    A -.-> PIO["PIO queue"]
```

* The counts and address channels do not write to memory, but to the **registers of the data
  channel**. So the DMA sets itself up for the next buffer.
* The address channel writes to a special register, `al3_read_addr_trig`, that also starts the data
  channel. The hardware ignores a start with a value of zero, which is what makes it stop.
* The counts and address channels go around their lists by themselves, as DMA channels can wrap their
  addresses at a power of two. This is why the lists must be aligned in memory.
* Going from one buffer to the next takes a small fraction of a microsecond. The queue of the PIO
  covers this, except for the very shortest steps: see burst pulse mode above 8 MHz.

### Keeping track

Core 1 keeps three numbers, which only ever increase:

| Number | Meaning |
|---|---|
| `published` | Entries that core 1 has written |
| `fetched` | Entries that the DMA has read, found from how far the address channel has got |
| `completed` | Entries that have been played. Events are counted at this point |

For example, with buffers 4 and 5 played, 6 being played and 7 ready:

```
entry       ...   4     5     6     7     8     9   ...
address           0     0    buf2  buf3   0     0
                              ^           ^
                              |           published = 8: core 1 writes here next
                              fetched = 7: the DMA has read entries 0 to 6
completed = 6: buffers of entries 4 and 5 are free, and their addresses are zero again
```

* A buffer is free if `published - completed` is less than four.
* Addresses are set back to zero once played. As there are more entries than buffers the DMA
  always meets a zero before it could come back to an old one, even if core 1 stops completely.
* In `play_buffer()` the size is written 2 µs before the address. The DMA reads them in the same
  order, so it can never use the new address with the old size.

### Gaps

If the DMA reads a zero then it stops, the PIO plays what is in its queue, and the board waits with
nothing charged. When core 1 next calls `poll()` and the buffer is ready it starts the DMA again
from that entry, and adds one to the number of **gaps** shown in the menus. No event is lost, but
those that follow are later than they should be.

## Starting, running and stopping

```mermaid
sequenceDiagram
    participant M as Menu (core 0)
    participant D as Dispatcher (core 1)
    participant G as Generator
    participant P as Player
    participant H as DMA and PIO
    M->>D: start(generator, SCALE, TRIM)
    Note over D: Discharge pixels, set DACs,<br/>program all delay lines
    D->>G: start(clock)
    D->>P: start()
    P->>H: take control of the pins
    loop until stopped
        D->>P: poll()
        Note over P: Count events played,<br/>restart after a gap
        D->>G: fill(free buffer)
        G-->>D: number of words and triggers
        D->>P: play_buffer()
        P->>H: add to the lists
    end
    M->>D: stop()
    D->>P: finish()
    Note over P,H: Present buffer, and perhaps<br/>the next, are completed
    D->>P: stop()
    P->>H: give back the pins
    Note over D: Trigger once, to be sure that<br/>nothing is charged
    D-->>M: stopped, numbers are exact
```

* **Starting.** The DMA starts once all four buffers are full, to have as much as possible in hand.
* **Running.** Each buffer is filled until it is full, or has 50 ms of events. So the events are
  prepared up to about 0.2 s ahead, or less at high rates, and the counts are only a little behind. A long
  wait for the next event is divided between buffers, so that this is true at any rate.
* **Stopping.** `finish()` sets to zero all entries but the next, which the DMA might be reading at
  that moment. The DMA then stops by itself, after at most two buffers. As they end between
  events, every event that was started is completed and counted, and nothing is left charged. Burst
  mode and the charge and hold test are exceptions: if stopped by hand the pixel may still be
  charged, and flashes once more when it is discharged.

### Rules for the two cores

* The menu gives the generator a **copy** of its settings before starting. Until it has stopped only
  core 1 uses the generator, so no locks are needed.
* Core 0 must not use the functions in `board.hpp` to control the board while events are running.
* The state of the dispatcher is the only thing that both cores write. Each writes it only when it
  is their turn: core 0 to start or stop, and core 1 to say that this has been done.
* Core 1 stays in its loop once it has been started. When settings are saved to flash core 0 must
  pause it, as neither core can run from flash at that time.

## The menus

Each mode has a menu, which owns both the settings and the generator that uses them. All but the
charge and hold test are derived from `EventMenu`, which does what is common to them:

```mermaid
classDiagram
    class SimpleItemValueMenu {
        draws the items and values
        event_loop()
    }
    class SavedStateSupplierConsumer {
        <<interface>>
        get_saved_state()
        set_saved_state(state)
    }
    class EventMenu {
        <<abstract>>
        SCALE, TRIM, frequency, Poisson
        start and stop
        numbers of events
    }
    SimpleItemValueMenu <|-- EventMenu
    SavedStateSupplierConsumer <|-- EventMenu
    EventMenu <|-- SingleLEDMenu
    EventMenu <|-- TwoLEDMenu
    EventMenu <|-- MuonMenu
    EventMenu <|-- BurstMenu
    SingleLEDMenu *-- SingleLEDGenerator
    TwoLEDMenu *-- TwoLEDGenerator
    MuonMenu *-- MuonGenerator
    BurstMenu *-- BurstGenerator
```

`EventMenu` handles the keys, timer and display in a fixed way, and calls these functions of the
derived class where the modes differ:

| Function | Called | To do |
|---|---|---|
| `process_setting_key()` | For each key while stopped | Change a setting. Returns `KEY_ACCEPTED`, `KEY_REFUSED` (beeps), or `KEY_UNKNOWN` to let `EventMenu` try the common keys: `s`, `t`, `d`, `f`, `+` and `-` |
| `limit_settings()` | After any change | Keep the intensities within the maximum voltage, and pixels on the board |
| `min_interval()` | After any change, and on starting | Give the shortest time between events that the board allows, in clock cycles. The maximum frequency comes from this |
| `set_setting_values()`, `set_progress_values()` | After any change, and twice a second while running | Set the text of the menu items |
| `set_first_pixel()` | On opening the menu | Take the pixel that is selected on the board, so that it is the same in all menus |
| `reason_not_to_start()` | On starting | Give a message if the settings are not possible, or `nullptr` |
| `start_dispatcher()` | On starting | **Configure the generator and start it** |
| `num_events_to_do()` | 100 times a second | Give the number after which to stop, or zero to continue |

### Launching the generator

This is what happens when `E` is pressed:

```mermaid
sequenceDiagram
    actor U as User
    participant E as EventMenu
    participant S as SingleLEDMenu
    participant G as SingleLEDGenerator
    participant D as EventDispatcher
    U->>E: E
    E->>S: reason_not_to_start()
    S-->>E: nullptr: possible
    E->>S: min_interval(clock)
    S-->>E: clock cycles
    E->>S: start_dispatcher(clock,<br/>min_interval, seed)
    S->>G: configure(<br/>settings, seed)
    Note over G: Copies settings,<br/>fills tables of<br/>random numbers
    S->>G: intervals().configure(<br/>Poisson, frequency, ...)
    S->>D: start(generator, SCALE, TRIM)
    Note over D: Continues<br/>on core 1
    loop twice a second
        E->>D: num_events(), num_gaps()
    end
    U->>E: E again, or<br/>leaves menu
    E->>D: stop()
    Note over E: Shows exact numbers,<br/>selects same pixel<br/>as before
```

The last step of starting is the only place where the type of generator matters. For single LED
events all of it is:

```cpp
void SingleLEDMenu::start_dispatcher(uint32_t clock_hz, uint64_t min_interval, uint32_t seed)
{
    generator_.configure(settings_, seed);
    generator_.intervals().configure(poisson_, frequency_, clock_hz, min_interval);
    EventDispatcher::instance().start(&generator_, scale_, trim_);
}
```

* There are two versions of `EventDispatcher::start()`. The compiler chooses the one for an
  `EventGenerator`, as here, or for a `SequenceGenerator`, as in `BurstMenu`.
* The seed is a true random number from the hardware, so each run is different.
* While running all keys that change settings are refused. This, with the generator having its own
  copy of the settings, is what makes it safe for core 1 to use it without locks.
* Ctrl-w saves the settings of the menu, using `get_saved_state()`. It is refused while running.
* Events stop when the menu is left for any reason, including a reboot, since `EventMenu` stops them
  in `event_loop_finishing()`. They continue if the terminal is disconnected.

### Where the menus are

All menus are members of `MainMenu`, so they exist all the time and remember their settings. Its
constructor puts each in a `SubMenu`, with the key that opens it, and registers it to have its
settings saved:

```cpp
pulsed_menu_("Pulsed mode", {
    {'1', "Single LED events", &single_led_menu_},
    ...
add_saved_state_supplier(&single_led_menu_);
```

`MuonMenu` has two rates in place of the common frequency, so it refuses the keys for that and does
not use it. `ChargeTestMenu` has little in common with the others, so is derived directly from
`SimpleItemValueMenu`, but it starts its generator in the same way.

## Adding a new type of event

1. Write a class derived from `EventGenerator`, with a structure for its settings. `generate()` is
   called for every event, so do any slow calculations beforehand. See `muon_generator.*`.
2. Use `IntervalGenerator` for periodic or Poisson intervals, and `ByteDistribution` for random
   intensities with any distribution.
3. Write a menu derived from `EventMenu`, as described [above](#the-menus). In `min_interval()` give
   the cost of the most complicated event, so that the intervals requested are possible.
4. Check that the largest event fits: `EventSequenceBuilder::max_words()` must be no more than
   `EventPlayer::BUFFER_WORDS`. At present this allows 58 pixels.
5. Add the menu to `MainMenu`: as a member, in the list of `pulsed_menu_`, and with
   `add_saved_state_supplier()`. Add the new files to `flasher/CMakeLists.txt`.

## How it is tested

| What | How |
|---|---|
| Steps for each event | `event_sequence_test`: thousands of random events, played into a model of the board that checks the timing needed by each chip |
| Buffers and DMA | `event_player_test`: the real code with a model of the DMA and PIO, that moves on by random amounts at every access |
| Generators | `two_led_generator_test`, `muon_generator_test`, `burst_test`, `charge_test_test` |
| Everything together | In the emulator, which has its own version of `EventPlayer` |

The real PIO and DMA have **not yet been tested on a Pico**. See the list of things to do in the
[README](../README.md#to-do).
