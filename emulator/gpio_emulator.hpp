#pragma once

#include <cstdint>

// Change GPIOs at the given time, in seconds, for use by the emulated PIO
void gpio_put_at_time(uint32_t mask, uint32_t value, double time);
