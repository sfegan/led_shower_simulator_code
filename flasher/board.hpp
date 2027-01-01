#pragma once

#include <cstdint>
#include <vector>

// Control of the flasher board. All changes to the control lines should be made
// through these functions, so that sequences and timing are defined only here.
//
// Rows and columns are numbered from 0 to 15.

namespace board {

// Values are the state of the two DAC select lines
enum class DAC {
    MAIN  = 0,  // XDAC  : amplitude, multiplied by SCALE
    SCALE = 1,  // XREF  : full scale of MAIN
    SPARE = 2,  // Not connected on the board
    TRIM  = 3   // XTRIM : offset added to MAIN x SCALE
};

// State of all the control lines
struct State {
    int dac_bus;
    int row;
    int col;
    int dac_select;
    bool dac_write;
    bool dac_enable;
    bool trigger;
    bool spi_clk;
    bool spi_dout;
    bool spi_col_enable;
    bool spi_all_enable;
    bool logger_output;
};

// Configure all control lines as outputs, in the low (inactive) state, wait
// for the board to power up and then reset it
void init();

// Put the board into a known state: outputs off, and all DACs and delays zero
void reset();

State read_state();

// Mask of all the GPIOs that control the board, i.e. all those in State except for
// the logger output
uint32_t control_pins();

// Set all of the above low. Nothing is connected or triggered in this state.
void all_low();

// Busy wait for at least the given time
void wait_us(uint32_t us);

// Stop charging, then lower the trigger, so that no LED can be lit
void outputs_off();

// ---- Version of the board, which determines the pixels that are fitted ----

constexpr int NUM_ROWS = 16;
constexpr int NUM_COLS = 16;

// Values are saved in flash so should not be changed
enum class Version {
    FULL_256     = 0,
    PROTOTYPE_64 = 1   // Two middle rows, two middle columns and four corners
};

struct Pixel {
    int row;
    int col;
};

Version version();
void set_version(Version version); // Selects first pixel if present one is not fitted
bool is_pixel_fitted(int row, int col);

// All pixels that are fitted, in order of cell number. To choose one at random
// pick a random element from this list.
const std::vector<Pixel>& fitted_pixels();

// ---- Durations of the parts of pulsed events, in ns, and clock frequency ----

// Defaults are cautious. Those marked * are estimates, to be checked on the board.
struct EventTimings {
    uint32_t dac_settle   = 2000;   // * DAC (100ns) and two op-amps
    uint32_t charge       = 1000;   // * Drivers turn on in 0.3us, then pixel charges
    uint32_t disconnect   = 600;    // * Drivers turn off in 0.3 to 0.5us
    uint32_t trigger      = 100;    // * DS1124 needs 40ns, pixel discharges in about 50ns
    uint32_t delay_settle = 50000;  // DS1124 maximum after a change in delay
    uint32_t spi_clock_khz = 5000;  // DS1124 maximum is 10MHz
};

const EventTimings& event_timings();
void set_event_timings(const EventTimings& timings);

// ---- Pixel selection ----

void select_pixel(int row, int col);

// ---- DACs ----

void set_dac_bus(int value);
void select_dac(DAC dac);
void set_dac_write(bool on);        // DAC follows the bus while this is on
void write_dac(DAC dac, int value); // Select DAC and latch value into it
void write_all_dacs(int main, int scale, int trim);

// Voltages of the DAC chain:
//   VDIST = dac_reference() x (SCALE/256 x MAIN/256 + TRIM/256)
// The board stops following this formula at about MAX_LINEAR_VDIST
constexpr float DEFAULT_DAC_REFERENCE = 10.0f;
constexpr float MAX_LINEAR_VDIST      = 11.5f;

float dac_reference();
void set_dac_reference(float voltage);

inline float main_dac_step(int scale) { return dac_reference()*scale/65536.0f; }
inline float calculate_vdist(int main, int scale, int trim) {
    return main*main_dac_step(scale) + dac_reference()*trim/256.0f;
}

// Highest value of MAIN for which VDIST does not exceed MAX_LINEAR_VDIST
int max_main_dac(int scale, int trim);

// ---- Charge and trigger ----

void set_dac_enable(bool on);       // Connect VDIST to the selected pixel
void set_trigger(bool on);
void pulse_trigger();
void charge_pixel();                // Using present DAC values. Trigger must be off

// Light the LED of the selected pixel continuously, using the present DAC
// values, by holding the trigger on while connecting the pixel
void start_dc();
void stop_dc();

// ---- Output to external data logger, on the spare GPIO ----

void enable_logger_output(bool on); // Pin is an input when not enabled
void set_logger_output(bool on);

// ---- Delay lines ----

void set_spi_clk(bool on);
void set_spi_dout(bool on);
void set_spi_col_enable(bool on);
void set_spi_all_enable(bool on);
void program_delay(int row, int col, int delay);
void program_all_delays(int delay);

} // namespace board
