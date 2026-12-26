#pragma once

// Replacement for the parts of the Pico SDK used by the firmware

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

typedef unsigned int uint;

// ---- Time ----

typedef uint64_t absolute_time_t;

absolute_time_t get_absolute_time();
void sleep_us(uint64_t us);
inline void sleep_ms(uint32_t ms) { sleep_us(1000ULL*ms); }
inline void busy_wait_us_32(uint32_t us) { sleep_us(us); }
inline absolute_time_t delayed_by_us(absolute_time_t t, uint64_t us) { return t + us; }
inline long long absolute_time_diff_us(absolute_time_t from, absolute_time_t to) {
    return static_cast<long long>(to - from);
}

// ---- Terminal ----

void stdio_init_all();
int putchar_raw(int c);
int getchar_timeout_us(uint32_t us);
inline bool stdio_usb_connected() { return true; }

// ---- GPIO ----

#define PICO_DEFAULT_LED_PIN 25
#define GPIO_OUT true
#define GPIO_IN false

uint32_t gpio_get_all();
void gpio_put_masked(uint32_t mask, uint32_t value);
inline bool gpio_get(uint pin) { return (gpio_get_all() >> pin) & 1; }
inline void gpio_put(uint pin, bool on) { gpio_put_masked(1U << pin, on ? 1U << pin : 0); }
inline void gpio_clr_mask(uint32_t mask) { gpio_put_masked(mask, 0); }
inline void gpio_init(uint) { }
inline void gpio_init_mask(uint32_t) { }
inline void gpio_set_dir(uint, bool) { }
inline void gpio_set_dir_out_masked(uint32_t) { }

// ---- ADC : temperature sensor only ----

inline void adc_init() { }
inline void adc_set_temp_sensor_enabled(bool) { }
inline void adc_select_input(uint) { }
inline uint16_t adc_read() { return 876; } // 27C

// ---- Second core, which is emulated by a thread ----

void multicore_launch_core1(void (*entry)());
inline bool flash_safe_execute_core_init() { return true; }
inline void __dmb() { std::atomic_thread_fence(std::memory_order_seq_cst); }

// ---- Random numbers ----

uint32_t get_rand_32();

// ---- Flash ----

#define PICO_OK 0
#define PICO_FLASH_SIZE_BYTES (2*1024*1024)
#define FLASH_SECTOR_SIZE 4096U
#define FLASH_PAGE_SIZE 256U
#define XIP_BASE (reinterpret_cast<uintptr_t>(emulated_flash))

extern uint8_t emulated_flash[PICO_FLASH_SIZE_BYTES];
void flash_range_erase(uint32_t offset, size_t size);
void flash_range_program(uint32_t offset, const uint8_t* data, size_t size);

inline uint32_t save_and_disable_interrupts() { return 0; }
inline void restore_interrupts(uint32_t) { }
inline int flash_safe_execute(void (*function)(void*), void* param, uint32_t) {
    function(param);
    return PICO_OK;
}

// ---- Others ----

void watchdog_enable(uint32_t delay_ms, bool pause_on_debug); // Reboots at once
