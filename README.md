# LED shower simulator firmware

Raspberry Pi Pico firmware for a fast LED flasher that simulates the light of
air showers, used to test fast cameras such as those of Cherenkov telescopes.

The flasher board has a 16 × 16 array of blue LEDs. Each pixel has its own
programmable **amplitude**, the voltage stored on a small capacitor, and its
own programmable **delay**, from an 8-bit delay line with steps of 0.25 ns. A
single trigger fires the whole array. A DC mode can instead light one LED
continuously, to simulate a star. The board design is in a separate
repository.

The firmware is controlled through a text menu over the Pico's USB serial port.

## Status

| Function | State |
|---|---|
| Manual control of every line on the board | Working |
| DC ("star") mode on one pixel, at a fixed level or with ramp up and down | Working |
| Programming the delay of one pixel, and test triggers | Working |
| Test of charge, hold and discharge times | Working in the emulator, uses PIO and DMA as below |
| Saving settings to flash | Working |
| Single LED events: fixed, random or sequential pixel, with fixed or random intensity and timing | Working in the emulator. PIO and DMA not tested on a Pico |
| Scan of DAC values for calibration of DC mode | Working, but results are not used yet |
| Calibration of pulsed mode | Not written yet |
| Two LED events: as above, with fixed or random delay between them | Working in the emulator, as above |
| Mixture of cosmic rays (single pixels) and muons (rings) | Working in the emulator, as above |
| Bursts of rapid pulses from one pixel | Working in the emulator, as above |
| Showers | Not written yet |

"Working" means that it builds and passes tests on a simulated Pico. The
current version has not been tested on the board.

## Installing

Ready-built files are attached to the GitHub releases of this repository, which
are updated automatically on each push to `main`:

| Board | File | Drive name |
|---|---|---|
| Pico 2 (RP2350) | `flasher-rp2350.uf2` | `RP2350` |
| Pico, Pico H (RP2040) | `flasher-rp2040.uf2` | `RPI-RP2` |

The firmware is intended for the Pico 2. It is still built for the original Pico, but
this is not used.

1. Hold down the BOOTSEL button on the Pico while connecting it to USB.
2. Copy the UF2 file to the drive that appears. The Pico restarts by itself.

The flasher board keeps the Pico switched off unless the board's +5 V supply is
present, so when the Pico is plugged into the board, **USB power alone is not
enough**.

## Building

You need CMake, the `arm-none-eabi` GCC toolchain and the
[Pico SDK](https://github.com/raspberrypi/pico-sdk) with its submodules. The
firmware has been built with version 2.2.0 of the SDK.

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S . -B build/pico2 -DCMAKE_BUILD_TYPE=Release
make -C build/pico2 -j4
```

This makes `build/pico2/flasher/flasher.uf2` for the Pico 2. For the original Pico add
`-DPICO_BOARD=pico`, and use a different build directory.

## Running without a board

The emulator runs the firmware in a terminal on a Mac or Linux computer. It
needs only CMake and a C++ compiler, not the Pico SDK or a Pico:

```sh
cmake -S emulator -B build/emulator
make -C build/emulator -j4
build/emulator/flasher_emulator
```

The menus work as on the Pico. **Press Ctrl-] to quit.** To see what the board
would do, such as which pixel is lit and at what voltage, run this in a second
terminal:

```sh
tail -F build/emulator/flasher_emulator.log
```

Saved settings are kept in `build/emulator/flasher_emulator.flash`. Delete it to
return to the default settings.

The model of the board is ideal. It has no settling times, diode voltage drops
or leakage, and does not calculate LED current or brightness. The temperature is
fixed. Events are played with the correct intervals, but it cannot show whether a
Pico would be fast enough. The log is limited to 2000 lines per second. It is useful for trying the
menus and checking control sequences, but not for checking timing.

## Tests

The tests run on a Mac or Linux computer, also without the Pico SDK, in about 40
seconds:

```sh
cmake -S tests -B build/tests
make -C build/tests -j4
ctest --test-dir build/tests -j4 --output-on-failure
```

They cover the menus, storage of settings, DC modes and events, using simulated
hardware. They cannot test the PIO, DMA or USB of a real Pico.

## Connecting

Use any terminal program that understands ANSI escape codes, for example on
macOS:

```sh
screen /dev/tty.usbmodem*
```

The menu adapts to the size of the terminal window. Press Ctrl-l to redraw it.
**Upper and lower case keys are different**, and only those shown in the menus are accepted. No menu
uses the key that opens it, so nothing is changed by pressing that twice.

**`$` makes any menu ignore all input until the next `$`**, and shows a message to say so. Files
of calibration coefficients start and end with it, so nothing happens if one is pasted into the
wrong menu.

## Menus

### Main menu

| Key | Action |
|---|---|
| `S` | Settings menu |
| `C` | Board calibration and test menu |
| `d` | DC star mode menu |
| `p` | Pulsed mode menu |
| `I` | Reinitialise the board: outputs off, all DACs and delays set to zero |
| Ctrl-b | Reboot (press and hold). Works in all menus |

The menus are arranged as follows:

* Settings (`S`)
  * Pixel calibration coefficients (`P`)
* Board calibration and test (`C`)
  * Engineering menu (`E`)
  * SPI test menu (`S`)
  * Charge and hold test (`H`)
  * DC star mode calibration (`D`)
* DC star mode (`d`)
  * Single channel fixed level (`f`)
  * Single channel ramp (`r`)
* Pulsed mode (`p`)
  * Single LED events (`1`)
  * Two LED events (`2`)
  * Cosmic rays and muons (`m`)
  * Burst pulse mode (`b`)

**Capital letters** are used for keys that act on the board directly, such as `E` to start
events, and for menus and settings that are not for general use, such as those for tests, and the settings menu.

Pixels are shown as a row letter `A`–`P` and a column number `1`–`16`. The cell
number printed on the board increases along each row, so `A1` is cell 1, `A16`
is cell 16, `B1` is cell 17 and `P16` is cell 256. The cursor keys, Home,
End, Page Up and Page Down select the pixel. They skip any that are not fitted on
the version of the board that is configured, and beep if there are none further
in that direction.

### Settings menu

| Key | Action |
|---|---|
| `v` | Version of the board: "256 LED" or "64 LED (Prototype)" |
| `r` | Reference voltage of the DACs, normally 10 V |
| `d` | Time for the DAC voltage to settle |
| `c` | Time to charge a pixel |
| `x` | Time to disconnect a pixel, before the trigger or a change in voltage |
| `t` | Duration of the trigger |
| `l` | Time for the DS1124 delay lines to settle after a change |
| `k` | SPI clock frequency for programming the delay lines, for example `5M`, the default, or `500k`. It is limited to between 300 kHz and 8.8 MHz (the maximum of the DS1124 is 10 MHz, but that is not possible with the clock of the Pico). The value shown is that really used, the nearest possible that is not faster |
| `f` | Restore the default reference voltage, times and SPI clock |
| `P` | Open the [pixel calibration coefficients](#pixel-calibration-coefficients) menu, which are saved separately |
| Ctrl-w | Save the settings of this menu to flash |

Add `n`, `u` or `m` to a time for ns, µs or ms, for example `100n` or `1u`. Without one it is in µs.
Times can be up to 1 ms, and at least 100 ns, or 50 ns for the trigger. They and the SPI clock are used only in pulsed mode: setting all
delay lines together at the start, and the SPI test menu, always use about 0.3 MHz. The defaults are
cautious, and set the maximum event rate. Reducing them too far does not damage
anything, but intensities or delays will be wrong.

The prototype has only rows `H` and `I`, columns `8` and `9`, and the four
corners. Settings must be saved, using Ctrl-w, or else they return
to their previous values at the next reboot.

### Engineering menu

Direct control of each line, for debugging the board. The lines stay as they
were set when you leave the menu.

| Key | Action |
|---|---|
| `<` `>` `S` `Z` | Decrease, increase, set or zero the value on the DAC bus |
| `C` | Select the DAC: MAIN, SCALE or TRIM |
| `W` | DAC write enable. The selected DAC follows the bus while on, and keeps its value when turned off |
| `V` | DAC voltage distribution: connects the voltage to the selected pixel |
| `T`, `P` | Toggle or pulse the trigger |
| `K` `D` `R` `A` | SPI clock, data, row/column enable and all enable |
| `G` | Spare GPIO 22, used for the data logger: 3.3 V when on, an input pulled low when off |
| `L` | LED on the Pico |
| `m` | Show the temperature of the Pico |

### Single LED events

Flashes one pixel at a time, continuously.

| Key | Action |
|---|---|
| `p` | Same pixel each time (shown by its name, e.g. `A1`), a random one (`RND`), or all in sequence (`SEQ`). Only pixels fitted on the board are used, and the sequence repeats in order of cell number |
| Cursors | Select the pixel, if fixed. Press `p` to come back to a fixed pixel: the cursors do nothing otherwise |
| `i` | Same intensity each time (shown by its value), or random (`RND`) |
| `<` `>` `m` | Decrease, increase or set the intensity (MAIN DAC), if fixed |
| `a` `b` | Minimum and maximum intensity, if random. All values are equally likely |
| `s` `t` | Set the SCALE and TRIM DACs |
| `d` | Periodic or Poisson distribution of the time between events |
| `f` | Set average frequency in Hz, from 0.1 Hz to the maximum shown. Add `k` or `M` for kHz or MHz, for example `2.5k`. This is so wherever a frequency is entered |
| `-` `+` | Decrease or increase the frequency. The step depends on the frequency, and is ten times larger if the key is held down |
| `E` | Start or stop |

The pixel and its mode share one line, as do the intensity and its mode. Ranges are
shown as `min-max`. Settings that are not used in the mode selected are shown as
`--`, and cannot be changed. No settings can be changed while running. Leaving the menu stops the events. The
maximum rate is set by the time that the board needs, not by whether the Pico can
generate events fast enough. If it cannot then the number of gaps increases, and
the events after each gap are late.

In Poisson mode the time between events is the minimum needed by the board plus a
random time with an exponential distribution, with the average that was requested.

### Two LED events

Flashes two different pixels with each trigger, the second after a delay. Settings
that each LED has are shown as `LED 1 / LED 2`, for example `A1 / NBR`, with those of
the LED being changed in reverse video. The voltage is shown once if it is the same
for both. Most keys are as for single LED events.

| Key | Action |
|---|---|
| `/` | Change the settings of the other LED |
| `p` | Pixel of this LED: fixed, `RND` or `SEQ`. For LED 2 also `NBR`: one of the eight around LED 1, chosen at random |
| Cursors | Select the pixel of this LED, if fixed |
| `i` | Intensity of this LED: fixed or `RND`. For LED 2 also `SAME` as LED 1 |
| `<` `>` `m` | Intensity of this LED, if fixed |
| `a` `b` | Minimum and maximum intensity if random, the same for both LEDs |
| `l` | Delay of LED 2 after LED 1 in ns, from 0 to 63.75 in steps of 0.25 |
| `y` | Fixed or random (`RND`) delay |
| `j` `k` | Minimum and maximum delay in ns, if random |
| `s` `t`, `d`, `-` `f` `+`, `E` | As for single LED events, and common to both LEDs |

* With LED 1 fixed and LED 2 in sequence every pixel is compared with the same
  reference, for example to calibrate the delays. With both in sequence every
  possible pair is flashed in turn.
* On the prototype the corners have no neighbors, so are not used for LED 1 if LED 2
  is a neighbor.
* The delay line of LED 1 is always at zero. The delay lines differ from each other
  by a nanosecond or so, which is not yet corrected, so if the delay is very short
  then LED 2 may flash first.
* Events are slowest, about 17 kHz, if delay lines must be changed for each event.
  This is so if the delay is random, or if it is not zero and neither pixel is fixed.

### Cosmic rays and muons

A random mixture of two types of event, each with its own average rate:

* **Cosmic rays**: a random pixel with a random intensity, from 0 to 255 on the MAIN DAC.
* **Muons**: a ring of pixels that flash together.

![Examples of muons](doc/muon_images.svg)

| Key | Action |
|---|---|
| `c` | Rate of cosmic rays in Hz, or 0 for none |
| `u` | Rate of muons in Hz, or 0 for none |
| `p` | Center of the muons: always the same pixel, or a random one each time |
| Cursors | Select the center, if fixed |
| `o` | Diameter of the ring: 3, 5, 7, 9, 11 or 13 pixels. The smallest is a diamond of four pixels |
| `<` `>` `i` | Intensity of the muons (MAIN DAC) |
| `g` | Gradient: the intensity goes from zero on one side of the ring to the full value on the other, in a direction that is random for each muon |
| `s` `t` | Set the SCALE and TRIM DACs, for both types |
| `E` | Start or stop |

* The center can be any pixel that is fitted, so rings near an edge are incomplete. On the
  prototype most of each ring is missing.
* Pixels are charged one after the other, so muons take longer to prepare: up to 60 µs, or
  130 µs with a gradient, for the largest. Nothing else can flash in that time. The
  menu shows the fraction of the time that is needed, which is limited to 90 %.
* The numbers of cosmic rays and muons are shown separately, to compare with a camera.
  They are exact once events have been stopped. While running they are a little behind.
  Compare only bright muons that are complete, as others may not trigger the camera: use a
  fixed center and no gradient. Set the rate of cosmic rays to zero, or low, so that few
  muons come in the dead time of the camera after another event.
* With TRIM at zero the dim part of a gradient is too low a voltage to give any light. Set
  TRIM to a little below the threshold of the LEDs, about 3 V, to avoid this.

### Burst pulse mode

Flashes one pixel periodically at up to 7.1 MHz, for example to test the dead time and
buffers of a camera. This is much faster than single LED events, as the pixel stays
connected to `VDIST` and charges again as soon as each trigger ends.

| Key | Action |
|---|---|
| Cursors | Select pixel |
| `<` `>` `m`, `s`, `t` | Set the intensity (MAIN DAC), and the SCALE and TRIM DACs |
| `-` `f` `+` | Frequency. The maximum depends on the duration of the trigger in the settings menu: 7.1 MHz with 100 ns, the default |
| `p` | Period, as an alternative to the frequency. Add `m`, `u` or `n` for ms, µs or ns, for example `10u`. It is rounded to a whole number of clock cycles, and the value shown is exact |
| `n` | Number of pulses, after which it stops, or 0 to continue until stopped |
| `V` | Experimental: disconnect the pixel from `VDIST` while the trigger is on |
| `D` | Experimental: value of the delay line of the pixel, 0 to 255 in steps of 0.25 ns |
| `E` | Start or stop |

Things to know, all from a simple simulation that must be checked on the board:

* The pixel charges only between triggers. Flashes have almost their full size if there is
  at least about 440 ns from the end of one trigger to the start of the next, half with
  140 ns, and may be too small to see at the maximum frequency:

  | Trigger | Full size up to | Half size at | Maximum |
  |---|---|---|---|
  | 100 ns (default) | 1.9 MHz | 4.2 MHz | 7.1 MHz |
  | 200 ns | 1.6 MHz | 2.9 MHz | 4.2 MHz |
* Above about 8 MHz there may be one longer interval in every 1023 pulses, when the DMA
  goes on to the next buffer. This is not counted as a gap.
* The first flash is a few percent brighter than the rest.
* They are brighter and longer than other flashes at the same voltage, as charge stored
  on the line to the row of pixels is added to that of the pixel itself.
* Use a voltage of about 6 V, the initial value, or less. At higher voltages there is
  also some continuous light while the trigger is on.
* The last flash of a fixed number is followed by faint light for up to 0.5 µs, while the
  pixel is disconnected. If stopped by hand there is one more flash.

There are two experimental settings, to compare the shapes of the flashes on the
prototype. They may be removed later.

* **Disconnect `VDIST` during trigger** (`V`). By simulation this removes most of the tail of the
  flash, and the faint light for as long as the trigger is on. The pixel must then charge
  from zero after each trigger, so for flashes to be full size **the period must be about
  0.4 µs or more** (2.5 MHz). Shorter periods are not refused.
* **Delay line** (`D`). The drivers take some 30 to 70 ns to turn off. A large delay, of up
  to about 64 ns, makes the pixel flash after this, when it is isolated as in the other
  modes. It has an effect only together with the setting above. It is programmed once, before
  the first pulse.

### SPI test menu

| Key | Action |
|---|---|
| `<` `>` `d` | Decrease, increase or set the delay (0–255) |
| `P` | Program the delay into the selected pixel |
| `T` | Send one trigger |
| `A` | Send triggers continuously at 10 Hz |

### Charge and hold test

Repeatedly charges one pixel, holds it with nothing connected, and then triggers it,
with adjustable times. This is to measure how quickly pixels charge and discharge, and
how much they leak.

| Key | Action |
|---|---|
| Cursors | Select pixel |
| `<` `>` `m`, `s`, `t` | Set the intensity (MAIN DAC), and the SCALE and TRIM DACs |
| `c` | Time to charge, 0.05 to 1000 µs |
| `g` | Hold mode: `fixed`, `scan` or `interleaved` |
| `h` | Time to hold, 0.001 ms to 100 s. In a scan this is the first time |
| `k` | Last hold time of the scan |
| `n` `r` | Number of hold times in the scan, and how many times each is repeated |
| `l` | Frequency of pulses to the data logger while holding, up to 100 kHz, or 0 for none. The first is at the start of the hold |
| `x` | Duration of the trigger, 0.05 to 1000 µs. The DS1124 needs at least 0.04 µs |
| `o` | Time from the end of the trigger to the next charge, 0.001 ms to 100 s |
| `E` | Start or stop |

A scan goes from the first to the last hold time in equal ratios, for example 1, 10,
100 and 1000 ms, and then stops. If `interleaved` then before every flash there is
another that is held for the first time, as a reference. The ratio of the two then does
not depend on slow changes in the LED or detector. A camera can find the hold time from
the time between flashes, since all else is constant.

The times are independent of those in the settings menu, and are exact to one clock
cycle (6.67 ns). Pulses are on GPIO 22, and are high for half of their period or
10 ms, whichever is shorter.

* **Charging:** look at the capacitor of the pixel with a scope, triggered by GPIO 16
  (charge). Or reduce the charge time until the flash becomes weaker.
* **Discharging:** look at the capacitor or LED, triggered by GPIO 17 (trigger).
* **Leakage:** measure the brightness of the flash as a function of hold time, using a
  scan, with a photodiode or camera. **Do
  not connect an ordinary probe or meter to the capacitor for this.** It is only
  150 pF, so with a 10 MΩ input it discharges in about 1.5 ms, much faster than the
  leakage. A buffer with an input of many GΩ and few pF is needed, and only this makes
  the logger pulses useful for leakage.

### DC star mode calibration

Scans the MAIN DAC from 0 to 255 with one pixel in DC mode, so that the LED
current or brightness can be measured at each step. SCALE and TRIM stay fixed.
For each step:

1. The light is off for a time (`o`).
2. Optionally (`f`), the pixel is charged to 8 V just before the end of this
   time. It then **flashes** about 10 µs before the light comes on. A camera can
   use the flash to identify the start of the step.
3. The light is on, at the level for this step, for a time (`h`).
4. Optionally (`l`), while the light is on, a number of **pulses are sent to a data
   logger**. They are spread evenly over the middle three quarters of this time, which
   allows the light to stabilise first. A single pulse is in the middle.

| Key | Action |
|---|---|
| Cursors | Select pixel |
| `s` `t` | Set the SCALE and TRIM DACs |
| `n` | Increment of MAIN at each step |
| `h` `o` | Times with the light on and off at each step, in seconds |
| `l` | Number of logger pulses at each step, or 0 for none. The maximum is 25 for each second that the light is on |
| `f` | Flash on or off |
| `E` | Start or stop |

Times are accurate to about 10–20 ms. The scan ends early if the next step would
exceed 11.5 V. The menu shows the voltages of the first and last steps (Vmin and
Vmax) and the step between them (Vstep), calculated from the settings. To hold one level
indefinitely use the single channel fixed level menu, under DC star mode. Settings cannot be
changed during a scan. If the terminal is disconnected the scan continues.

The logger pulses are 3.3 V, active high and 10 ms long, on GPIO 22 (pin 4 of
connector J3, with ground on pin 1). The pin is an input except during a scan
with the pulses turned on, or when turned on in the engineering menu.

### Single channel fixed level

Lights one pixel **continuously** at a fixed level, for example to measure the
LED current or brightness as a function of voltage.

| Key | Action |
|---|---|
| Cursors | Change pixel. If the light is on, it moves to the new pixel |
| `L` | Light on or off |
| `v` | Set `VDIST` in volts. MAIN is set to the nearest step |
| `<` `>` `m` `z` | Decrease, increase, set or zero MAIN |
| `s` | SCALE: sets the step size of MAIN, which is shown in mV |
| `-` `+` `t` | TRIM: voltage when MAIN is zero |

The menu shows `VDIST` calculated from the DACs, not measured, and refuses
settings above 11.5 V. It also shows the time since the light was turned on or
the level changed, as the brightness takes some seconds to stabilise while the
LED warms up. The light is turned off on leaving the menu.

### Single channel ramp

Lights one pixel **continuously**: the brightness rises, holds and falls again.

| Key | Action |
|---|---|
| `<` `>` `s` | SCALE: how far the voltage rises above the offset |
| `-` `+` `o` | TRIM: voltage at the start and end of the ramp |
| `u` `h` `d` | Times to ramp up, hold and ramp down, in seconds |
| `E` | Start or stop |

The menu shows the voltage at the start and at the peak of the ramp. The peak is
limited to 11.5 V, while keeping the ramp times that were set.

The LED only starts to conduct at about 6–7 V, so the offset should be set close
to that, for example 160 (6.25 V). With the initial scale and offset of zero
there is no light. See the limits below.

## How the board is controlled

### Amplitude

Three 8-bit DACs set the voltage `VDIST` that charges the selected pixel:

```
VDIST = 10 V × (SCALE/256 × MAIN/256 + TRIM/256)
```

| DAC | Purpose |
|---|---|
| MAIN | Amplitude |
| SCALE | Full scale of MAIN |
| TRIM | Offset, to avoid using the range of MAIN below the LED threshold |

**The voltage stops following this formula at about 11.5 V**, although the DACs
can ask for almost 20 V. All of the menus
enforce this limit, except for the engineering menu.

### Flashing a pixel

1. Select the pixel, and set the DACs to the voltage required.
2. Turn DAC voltage distribution on, then off, to charge the pixel.
3. Raise the trigger. After its programmed delay the pixel flashes and is left
   discharged. It must be charged again before each flash.

The trigger must be low while pixels are charging. If it is high then the LED is
lit continuously, which is how DC mode works. A pixel can only be charged
upwards: to lower its voltage, discharge it first with a trigger.

The capacitor is small (150 pF), so its charge leaks away. The trigger should
follow soon after charging, which cannot be done reliably by hand from the
engineering menu.

### Delay

Each step adds 0.25 ns to a minimum delay of about 20 ns. Both vary from chip to
chip and will need calibration.

### Pico pins

| GPIO | Name in `flasher.hpp` | Function |
|---|---|---|
| 0–7 | `VDAC_BASE_PIN` | DAC data bus, bit 0 first |
| 8–11 | `ROW_A_BASE_PIN` | Row address |
| 12–15 | `COL_A_BASE_PIN` | Column address |
| 16 | `DAC_EN_PIN` | Charge the selected pixel |
| 17 | `TRIG_PIN` | Trigger |
| 18, 19 | `SPI_CLK_PIN`, `SPI_DOUT_PIN` | Delay line clock and data |
| 20 | `SPI_COL_EN_PIN` | Enable the delay line of the selected pixel |
| 21 | `SPI_ALL_EN_PIN` | Enable all delay lines |
| 22 | `SPARE_PIN` | Pulse to external data logger |
| 26 | `DAC_WR_PIN` | DAC write |
| 27, 28 | `DAC_SEL_BASE_PIN` | DAC selection |

### At startup

All lines are set low, so nothing can light. After 100 ms, to allow the delay
lines to power up, all DACs and delays are set to zero. Saved settings are then
loaded, but nothing is turned on.

### Stopping events

When pulsed events are stopped those in the buffer that is being played, and perhaps the
next, are completed first, which takes up to about 0.2 s. The number of events shown is
then exactly the number of triggers, and nothing is left charged.

## Pixel calibration coefficients

This menu, which is opened with `P` in the settings menu, shows the coefficients of each pixel. At present there is only one, the
**zero delay offset**: the time in ns at which the pixel flashes when its delay line is set to zero,
relative to the others. It is positive if the pixel is late. The coefficients are **not yet used**
by any other menu.

| Key | Action |
|---|---|
| Cursors | Change column and row |
| `d` | Change the zero delay offset of this pixel, from -20 to 20 ns |
| `u` | Upload a data file: press this, then paste the contents of the file into the terminal |
| `x` | Export a data file, which can be copied from the terminal, and uploaded again |
| Ctrl-w | Save the coefficients to flash. They are **not** saved until this is pressed |

The file looks like this:

```
$ delay_calib_table
# Anything after a # is a comment
A1   0.750
A2  -0.500
end 2 $
```

* The number at the end is the number of pixels, to detect missing lines
* Pixels that are not in the file keep the values that they had
* Columns can be separated by spaces, tabs or a comma. Decimals must use a point
* There must be no `$` other than the first and last characters
* If there is any mistake the whole file is refused, with the number of the line, and nothing changes

## Saved settings

Ctrl-w saves the settings of **the menu that is open, and no others**, which are loaded again
at startup. It works in the settings menu, pixel calibration coefficients menu, and all menus that light
LEDs, other than the engineering menu. The pixel is not saved, nor the center of muons. Settings
that are changed but not saved are kept until the next reboot.

It is refused while there is light or events are running, as the Pico stops for some tens of
milliseconds while writing.

Two copies are kept at the end of the flash, each with a checksum, and are
written alternately. If power is lost during a save the previous copy is used.
Installing new firmware does not normally erase them.

## Code

| Path | Contents |
|---|---|
| `flasher/flasher.cpp` | `main()` |
| `flasher/flasher.hpp` | Pin assignments |
| `flasher/board.*` | **All control of the board**: DACs, pixel selection, trigger, delay lines |
| `flasher/pixel_keys.*` | Selection of pixels with the cursor keys |
| `flasher/*_menu.*` | The menus described above |
| `flasher/calibration_table.*` | Calibration coefficients, and reading and writing of their files |
| `flasher/event.hpp` | Definition of an event, and interface of event generators |
| `flasher/single_led_*`, `flasher/two_led_*`, `flasher/muon_*` | Generator and menu for each type of event |
| `flasher/event_menu.*` | Base of these menus, with what is common to all types |
| `flasher/interval_generator.*` | Periodic or Poisson time between events |
| `flasher/random.*` | Fast random numbers |
| `flasher/event_sequence.*` | Converts events to sequences of pin states. **All timing of pulses is here**, other than what can be changed in the settings menu, which is in `board.hpp` |
| `flasher/sequence.hpp` | Definition of a sequence, and interface of sequence generators |
| `flasher/event_player.*` | Plays sequences with the PIO and DMA |
| `flasher/event_dispatcher.*` | Runs the above on core 1 |
| `emulator/` | Emulator of the Pico and board, to run the firmware on a computer |
| `doc/` | Description of how pulsed events work. Drawing of muons, and script that makes it |
| `tests/` | Tests that run on a computer |
| `common/menu*`, `common/input_menu.*`, `common/popup_menu.*`, `common/save_popup.*`, `common/ignore_input_popup.*`, `common/sub_menu.*`, `common/reboot_menu.*` | Text menu system |
| `common/saved_state.*` | Storage of settings in flash |
| `common/build_date.*` | Finds the most recent build date of all the files, shown in the main menu |

Events are generated on core 1, ahead of time, and played by the PIO, fed by DMA, so that the
timing does not depend on either CPU. [How pulsed events work](doc/pulsed_events.md) describes
this in detail, and how to add a new type of event.

Guidelines:

* Menus should use the functions in `board.hpp` rather than set pins directly,
  so that sequences and timing are defined in one place.
* `common/` is shared with another project, `led_array`, by copying. It should
  not depend on anything specific to the flasher.
* To add a menu, derive from `SimpleItemValueMenu`, make it a member of
  `MainMenu`, and add it to one of the `SubMenu` lists in the `MainMenu`
  constructor. `spi_test_menu.*` is a short example.
* To save its settings, a menu must also derive from
  `SavedStateSupplierConsumer` and be registered in the `MainMenu` constructor. `dc_ramp_menu.*` is an example. Change the version
  number if the meaning of the saved values changes.

## To do

As of December 2026 nothing since May 2025 has been run on a Pico or the board.

### Check on a bare Pico

- [ ] Menus work over USB, on a Pico 2
- [ ] Settings are kept after Ctrl-w in the settings menu and a power cycle, including after events have
      been run, when core 1 is active. Save several times in a row, and check that
      USB stays connected
- [ ] Export a file of calibration coefficients, and paste it back, with nothing lost over USB
- [ ] Pico temperature is reasonable (`m` in the engineering menu)
- [ ] Logger output: `G` in the engineering menu, then a calibration scan with the
      logger set to 3. 3.3 V pulses of 10 ms on GPIO 22, evenly spaced in each step
- [ ] Event timing on a scope, with single LED events at 1 kHz. GPIO 16 (charge) is
      high for 1 µs, ending 0.6 µs before GPIO 17 (trigger), which is high for 0.1 µs
- [ ] Number of events shown after stopping is the same as that counted by a scope or counter
      on GPIO 17. There is one more trigger before starting, and one after stopping, with
      nothing charged
- [ ] Maximum event rate before the number of gaps increases, for fixed and random
      settings and for periodic and Poisson timing

### Check on the prototype board

- [ ] Select "64 LED (Prototype)" in the settings menu, and save with Ctrl-w
- [ ] `VDIST` on TP5 agrees with the menus, at a few settings
- [ ] Each pixel lights in DC mode, and pixel names match the cells on the board
- [ ] Delay of a pixel follows the value set in the SPI test menu, and programming
      one pixel does not change others
- [ ] First flashes: one fixed pixel at 100 Hz
- [ ] Shorten the times in the settings menu if possible: DAC settling, charging and
      disconnecting, and settling of the delay lines (50 µs is their maximum)
- [ ] Shortest trigger that discharges a pixel completely. The default of 100 ns comes from
      simulation: 50 ns to empty a pixel whose drivers turn off at the trigger, but those on the board are slower. With a photodiode and a bright pixel, reduce the duration of the
      trigger in the settings menu until the flash changes, or the next flash of the same pixel does.
      Then change the default if necessary
- [ ] Charge, discharge and leakage times of pixels, with the charge and hold test
- [ ] Burst pulse mode: shape of flashes with the two experimental settings. Then keep the
      better, or remove them
- [ ] Burst pulse mode: spacing of the pulses above 8 MHz (a bare Pico is enough), and size and length of flashes as a function of frequency and voltage

### Firmware to write

- [ ] Maximum distance between random pairs of pixels in two LED events
- [ ] Correct the delays for differences between delay lines, once calibrated. The
      first pixel will need a small delay, so that corrections can be of either sign
- [ ] Faster events with random pixels and delays, if the present limit of about 17 kHz
      matters in practice. Choose pixels several events ahead, and do not use a pixel
      again too soon, so that its delay line can be programmed, and settle, while other
      events are flashed. Programming a pixel also enables the delay lines of the others
      in its column, so first check on the board if that disturbs their delays. If it
      does then also avoid columns that were programmed in the last 50 µs
- [ ] In Poisson mode events become almost periodic close to the maximum rate, as the
      time between them is the minimum for the board plus a random part. See if this
      matters in practice. Could show the minimum time in the menu
- [ ] Other distributions of random intensity than uniform. Use
      `ByteDistribution::set_weights`
- [ ] Showers, with a model for their shape, size and intensity
- [ ] Table of DC calibration results for each pixel, and setting the brightness of a
      star from it. Decide on the format after the first real scans
- [ ] Calibration of pulsed mode: intensity and delay of each pixel

### Other

- [ ] Test the changes made to `led_array` in December 2026 on that hardware

## Licence

GNU General Public License, version 3. See [LICENSE](LICENSE).
