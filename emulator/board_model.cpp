#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <string>

#include "pico_emulator.hpp"
#include "board.hpp"
#include "flasher.hpp"
#include "pixel_keys.hpp"
#include "board_model.hpp"

namespace {
    bool is_on(uint32_t gpio, int pin) { return (gpio >> pin) & 1; }
    int row(uint32_t gpio) { return (gpio >> ROW_A_BASE_PIN) & 0xF; }
    int col(uint32_t gpio) { return (gpio >> COL_A_BASE_PIN) & 0xF; }

    std::string name(int ipixel)
    {
        return pixel_name(ipixel/16, ipixel%16) + " (cell " + std::to_string(ipixel+1) + ")";
    }
}

BoardModel::BoardModel()
{
    std::fill(std::begin(dac_), std::end(dac_), -1); // Unknown until written
}

void BoardModel::log(const char* format, ...)
{
    if(log_ == nullptr) {
        return;
    }
    // Limit size of log for high event rates
    constexpr int MAX_LINES_PER_SECOND = 2000;
    if(long(time_) != log_second_) {
        if(log_lines_ > MAX_LINES_PER_SECOND) {
            fprintf(log_, "             ... %d more lines in this second not shown\n",
                log_lines_ - MAX_LINES_PER_SECOND);
        }
        log_second_ = time_;
        log_lines_ = 0;
    }
    if(++log_lines_ > MAX_LINES_PER_SECOND) {
        return;
    }
    fprintf(log_, "%13.6f  ", time_);
    va_list args;
    va_start(args, format);
    vfprintf(log_, format, args);
    va_end(args);
    fputc('\n', log_);
    fflush(log_);
}

double BoardModel::vdist() const
{
    double v = board::calculate_vdist(std::max(dac_[0],0), std::max(dac_[1],0),
        std::max(dac_[3],0));
    return std::min(v, double(board::MAX_LINEAR_VDIST));
}

void BoardModel::update(uint32_t gpio, double time)
{
    time_ = time;
    if(gpio == gpio_) {
        return;
    }
    update_dacs(gpio);
    update_delay_lines(gpio);
    update_pixels(gpio);
    if(is_on(gpio, SPARE_PIN) and not is_on(gpio_, SPARE_PIN)) {
        log("Logger pulse");
    }
    gpio_ = gpio;
}

void BoardModel::update_dacs(uint32_t gpio)
{
    static const char* names[] = {"MAIN", "SCALE", "SPARE", "TRIM"};
    if(is_on(gpio, DAC_WR_PIN)) {
        int idac = (gpio >> DAC_SEL_BASE_PIN) & 3;
        int value = (gpio >> VDAC_BASE_PIN) & 0xFF;
        if(dac_[idac] != value) {
            dac_[idac] = value;
            log("DAC %-5s = %3d, VDIST = %.3f V", names[idac], value, vdist());
        }
    }
}

void BoardModel::update_delay_lines(uint32_t gpio)
{
    bool all = is_on(gpio, SPI_ALL_EN_PIN);
    int changed = 0;
    int last_changed = 0;
    for(int ipixel=0; ipixel<256; ++ipixel) {
        Pixel& pixel = pixels_[ipixel];
        bool row_on = all or ipixel/16 == row(gpio);
        bool enable = all or (is_on(gpio, SPI_COL_EN_PIN) and ipixel%16 == col(gpio));
        bool clock = row_on and is_on(gpio, SPI_CLK_PIN);
        bool data = row_on and is_on(gpio, SPI_DOUT_PIN);
        if(enable and not pixel.enable) {
            pixel.shift_register = std::max(pixel.delay, 0);
            pixel.shifted = false;
        }
        if(enable and clock and not pixel.clock) {
            pixel.shift_register = ((pixel.shift_register << 1) | data) & 0xFF;
            pixel.shifted = true;
        }
        // Other pixels in the column are also enabled, but have no clock
        if(pixel.enable and not enable and pixel.shifted
                and pixel.shift_register != pixel.delay) {
            pixel.delay = pixel.shift_register;
            last_changed = ipixel;
            ++changed;
        }
        pixel.enable = enable;
        pixel.clock = clock;
    }
    if(changed) {
        int delay = pixels_[last_changed].delay;
        std::string which = changed==1 ? name(last_changed) : std::to_string(changed) + " pixels";
        log("Delay of %s = %d (about %.2f ns)", which.c_str(), delay, 20 + 0.25*delay);
    }
}

void BoardModel::update_pixels(uint32_t gpio)
{
    bool trigger = is_on(gpio, TRIG_PIN);
    bool connected = is_on(gpio, DAC_EN_PIN);
    int selected = 16*row(gpio) + col(gpio);

    // Charging of capacitor, which can only increase its voltage
    int charging_pixel = (connected and not trigger) ? selected : -1;
    if(charging_pixel_ >= 0 and charging_pixel != charging_pixel_) {
        log("%s charged to %.3f V", name(charging_pixel_).c_str(),
            pixels_[charging_pixel_].voltage);
    }
    if(charging_pixel >= 0) {
        pixels_[selected].voltage = std::max(pixels_[selected].voltage, vdist());
    }
    charging_pixel_ = charging_pixel;

    if(trigger and not is_on(gpio_, TRIG_PIN)) {
        int nflash = 0;
        for(int ipixel=0; ipixel<256; ++ipixel) {
            if(pixels_[ipixel].voltage > 0) {
                ++nflash;
                log("FLASH %s from %.3f V, delay %d", name(ipixel).c_str(),
                    pixels_[ipixel].voltage, pixels_[ipixel].delay);
                pixels_[ipixel].voltage = 0;
            }
        }
        if(nflash == 0) {
            log("Trigger, no pixels charged");
        }
    }

    // Continuous light
    int lit_pixel = (connected and trigger) ? selected : -1;
    double voltage = vdist();
    if(lit_pixel_ >= 0 and lit_pixel != lit_pixel_) {
        log("%s DC off", name(lit_pixel_).c_str());
    }
    if(lit_pixel >= 0 and (lit_pixel != lit_pixel_ or voltage != lit_voltage_)) {
        log("%s DC on at %.3f V", name(lit_pixel).c_str(), voltage);
    }
    lit_pixel_ = lit_pixel;
    lit_voltage_ = voltage;
}
