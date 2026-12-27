#include <pico/stdlib.h>

#include "build_date.hpp"
#include "flasher.hpp"
#include "board.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr uint32_t VDAC_MASK    = 0xFFU << VDAC_BASE_PIN;
    constexpr uint32_t ROW_MASK     = 0xFU << ROW_A_BASE_PIN;
    constexpr uint32_t COL_MASK     = 0xFU << COL_A_BASE_PIN;
    constexpr uint32_t DAC_SEL_MASK = 0x3U << DAC_SEL_BASE_PIN;

    constexpr uint32_t ALL_MASK = VDAC_MASK | ROW_MASK | COL_MASK | DAC_SEL_MASK
        | (1U << DAC_EN_PIN)
        | (1U << TRIG_PIN)
        | (1U << SPI_CLK_PIN)
        | (1U << SPI_DOUT_PIN)
        | (1U << SPI_COL_EN_PIN)
        | (1U << SPI_ALL_EN_PIN)
        | (1U << DAC_WR_PIN);

    // Time for lines to settle between the steps of a sequence. The slowest
    // requirement is 50ns, for the DS1124 clock and enable pulses.
    constexpr uint32_t SETTLE_US = 1;

    // The DS1124 needs a trigger of at least 40ns, and the pixel capacitor is
    // discharged fully (time constant 15ns) only while the trigger is high.
    constexpr uint32_t TRIGGER_US = 1;

    // Time for VDIST to settle after the DACs change
    constexpr uint32_t DAC_SETTLE_US = 10;

    // Time to charge a pixel. The drivers take up to about 0.3us to turn on, and
    // the capacitor charges in well under 1us, but with a slow tail.
    constexpr uint32_t CHARGE_US = 10;

    // Maximum time for the DS1124 to be ready after power is applied
    constexpr uint32_t POWER_UP_MS = 100;

    // Clock value into the enabled delay line(s), most significant bit first.
    // The data is stable around both edges of the clock, which is left low.
    void shift_out_delay(int delay)
    {
        for(int ibit=7; ibit>=0; --ibit) {
            board::set_spi_dout((delay >> ibit) & 1);
            board::wait_us(SETTLE_US);
            board::set_spi_clk(true);
            board::wait_us(SETTLE_US);
            board::set_spi_clk(false);
            board::wait_us(SETTLE_US);
        }
        board::set_spi_dout(false);
    }

    board::Version board_version = board::Version::FULL_256;
    float dac_reference_voltage = board::DEFAULT_DAC_REFERENCE;
    board::EventTimings timings;

    std::vector<board::Pixel> find_fitted_pixels()
    {
        std::vector<board::Pixel> pixels;
        for(int row=0; row<board::NUM_ROWS; ++row) {
            for(int col=0; col<board::NUM_COLS; ++col) {
                if(board::is_pixel_fitted(row, col)) {
                    pixels.push_back({row, col});
                }
            }
        }
        return pixels;
    }

    std::vector<board::Pixel>& pixel_list()
    {
        static std::vector<board::Pixel> the_list = find_fitted_pixels();
        return the_list;
    }
}

void board::init()
{
    gpio_init_mask(ALL_MASK);
    gpio_clr_mask(ALL_MASK);
    gpio_set_dir_out_masked(ALL_MASK);
    gpio_init(SPARE_PIN); // Input until needed
    sleep_ms(POWER_UP_MS);
    reset();
}

void board::reset()
{
    outputs_off();
    enable_logger_output(false);
    set_dac_write(false);
    wait_us(SETTLE_US);
    write_dac(DAC::MAIN, 0);
    write_dac(DAC::SCALE, 0);
    write_dac(DAC::TRIM, 0);
    select_dac(DAC::MAIN);
    program_all_delays(0);
    select_pixel(0, 0);
}

board::State board::read_state()
{
    uint32_t all_gpio = gpio_get_all();
    auto is_on = [all_gpio](int pin) { return ((all_gpio >> pin) & 1U) != 0; };
    State state;
    state.dac_bus        = (all_gpio & VDAC_MASK) >> VDAC_BASE_PIN;
    state.row            = (all_gpio & ROW_MASK) >> ROW_A_BASE_PIN;
    state.col            = (all_gpio & COL_MASK) >> COL_A_BASE_PIN;
    state.dac_select     = (all_gpio & DAC_SEL_MASK) >> DAC_SEL_BASE_PIN;
    state.dac_write      = is_on(DAC_WR_PIN);
    state.dac_enable     = is_on(DAC_EN_PIN);
    state.trigger        = is_on(TRIG_PIN);
    state.spi_clk        = is_on(SPI_CLK_PIN);
    state.spi_dout       = is_on(SPI_DOUT_PIN);
    state.spi_col_enable = is_on(SPI_COL_EN_PIN);
    state.spi_all_enable = is_on(SPI_ALL_EN_PIN);
    state.logger_output  = is_on(SPARE_PIN);
    return state;
}

uint32_t board::control_pins()
{
    return ALL_MASK;
}

void board::all_low()
{
    outputs_off();
    gpio_clr_mask(ALL_MASK);
}

void board::wait_us(uint32_t us)
{
    // The SDK counts ticks of the 1us timer, and the first tick can come at
    // any moment, so one more is needed to guarantee the time requested
    busy_wait_us_32(us + 1);
}

void board::outputs_off()
{
    set_dac_enable(false);
    set_trigger(false);
}

board::Version board::version()
{
    return board_version;
}

void board::set_version(Version version)
{
    board_version = version;
    pixel_list() = find_fitted_pixels();
    auto state = read_state();
    if(not is_pixel_fitted(state.row, state.col)) {
        outputs_off();
        wait_us(SETTLE_US);
        select_pixel(pixel_list().front().row, pixel_list().front().col);
    }
}

bool board::is_pixel_fitted(int row, int col)
{
    if(row < 0 or row >= NUM_ROWS or col < 0 or col >= NUM_COLS) {
        return false;
    }
    if(board_version == Version::PROTOTYPE_64) {
        bool middle = row == 7 or row == 8 or col == 7 or col == 8;
        bool corner = (row == 0 or row == NUM_ROWS-1) and (col == 0 or col == NUM_COLS-1);
        return middle or corner;
    }
    return true;
}

const std::vector<board::Pixel>& board::fitted_pixels()
{
    return pixel_list();
}

void board::select_pixel(int row, int col)
{
    gpio_put_masked(ROW_MASK | COL_MASK,
        ((uint32_t(row) << ROW_A_BASE_PIN) & ROW_MASK)
        | ((uint32_t(col) << COL_A_BASE_PIN) & COL_MASK));
}

float board::dac_reference()
{
    return dac_reference_voltage;
}

void board::set_dac_reference(float voltage)
{
    dac_reference_voltage = voltage;
}

const board::EventTimings& board::event_timings()
{
    return timings;
}

void board::set_event_timings(const EventTimings& new_timings)
{
    timings = new_timings;
}

int board::max_main_dac(int scale, int trim)
{
    int main = 255;
    while(main > 0 and calculate_vdist(main, scale, trim) > MAX_LINEAR_VDIST) {
        --main;
    }
    return main;
}

void board::set_dac_bus(int value)
{
    gpio_put_masked(VDAC_MASK, (uint32_t(value) << VDAC_BASE_PIN) & VDAC_MASK);
}

void board::select_dac(DAC dac)
{
    gpio_put_masked(DAC_SEL_MASK, uint32_t(dac) << DAC_SEL_BASE_PIN);
}

void board::set_dac_write(bool on)
{
    gpio_put(DAC_WR_PIN, on);
}

void board::write_dac(DAC dac, int value)
{
    select_dac(dac);
    set_dac_bus(value);
    wait_us(SETTLE_US);
    set_dac_write(true);
    wait_us(SETTLE_US);
    set_dac_write(false);
    wait_us(SETTLE_US);
}

void board::write_all_dacs(int main, int scale, int trim)
{
    // Zero MAIN while changing the others, so that VDIST never exceeds both its
    // old and new values
    write_dac(DAC::MAIN, 0);
    write_dac(DAC::SCALE, scale);
    write_dac(DAC::TRIM, trim);
    write_dac(DAC::MAIN, main);
}

void board::set_dac_enable(bool on)
{
    gpio_put(DAC_EN_PIN, on);
}

void board::set_trigger(bool on)
{
    gpio_put(TRIG_PIN, on);
}

void board::pulse_trigger()
{
    set_trigger(true);
    wait_us(TRIGGER_US);
    set_trigger(false);
}

void board::charge_pixel()
{
    wait_us(DAC_SETTLE_US);
    set_dac_enable(true);
    wait_us(CHARGE_US);
    set_dac_enable(false);
    wait_us(SETTLE_US);
}

void board::enable_logger_output(bool on)
{
    gpio_put(SPARE_PIN, false);
    gpio_set_dir(SPARE_PIN, on ? GPIO_OUT : GPIO_IN);
}

void board::set_logger_output(bool on)
{
    gpio_put(SPARE_PIN, on);
}

void board::start_dc()
{
    // The trigger must be on before the pixel is connected, otherwise it would
    // charge up and then flash
    set_trigger(true);
    wait_us(DAC_SETTLE_US);
    set_dac_enable(true);
}

void board::stop_dc()
{
    // Disconnect the pixel first, leaving the trigger on so that it discharges
    set_dac_enable(false);
    wait_us(SETTLE_US);
    set_trigger(false);
}

void board::set_spi_clk(bool on)
{
    gpio_put(SPI_CLK_PIN, on);
}

void board::set_spi_dout(bool on)
{
    gpio_put(SPI_DOUT_PIN, on);
}

void board::set_spi_col_enable(bool on)
{
    gpio_put(SPI_COL_EN_PIN, on);
}

void board::set_spi_all_enable(bool on)
{
    gpio_put(SPI_ALL_EN_PIN, on);
}

void board::program_delay(int row, int col, int delay)
{
    // The address must only change while the clock and enables are low.
    // Otherwise a clock edge could reach a delay line in the previously
    // selected column before its enable goes away, and corrupt its value.
    set_spi_clk(false);
    set_spi_col_enable(false);
    set_spi_all_enable(false);
    wait_us(SETTLE_US);
    select_pixel(row, col);
    wait_us(SETTLE_US);
    set_spi_col_enable(true);
    wait_us(SETTLE_US);
    shift_out_delay(delay);
    set_spi_col_enable(false); // Transfers the value to the delay line
    wait_us(SETTLE_US);
    select_pixel(0, 0);
}

void board::program_all_delays(int delay)
{
    set_spi_clk(false);
    set_spi_col_enable(false);
    set_spi_all_enable(false);
    wait_us(SETTLE_US);
    set_spi_all_enable(true);
    wait_us(SETTLE_US);
    shift_out_delay(delay);
    set_spi_all_enable(false); // Transfers the value to the delay lines
    wait_us(SETTLE_US);
}
