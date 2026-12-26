#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstddef>
#include <string>
#include <vector>
#include <deque>
typedef unsigned uint; typedef uint64_t absolute_time_t;
extern uint64_t now_us; extern uint32_t gpio; extern bool irq_on; extern int erases; extern uint8_t* flash_mem;
extern uint32_t gpio_at_erase;
struct Key{int c; uint64_t wait;}; extern std::deque<Key> keys; extern std::string screen;
struct Done{}; struct Reboot{};
inline absolute_time_t get_absolute_time(){return now_us;}
inline absolute_time_t delayed_by_us(absolute_time_t t,uint64_t d){return t+d;}
inline long long absolute_time_diff_us(absolute_time_t a,absolute_time_t b){return (long long)(b-a);}
inline void sleep_us(uint64_t u){now_us+=u;} inline void sleep_ms(uint32_t m){now_us+=1000ull*m;}
inline bool stdio_usb_connected(){return true;}
inline int putchar_raw(int c){screen.push_back((char)c);return c;}
inline int getchar_timeout_us(uint32_t t){ if(keys.empty())throw Done(); Key&k=keys.front(); if(k.wait>t){k.wait-=t;now_us+=t+1;return -1;} now_us+=k.wait+1;int c=k.c;keys.pop_front();return c;}
inline uint32_t gpio_get_all(){return gpio;} inline bool gpio_get(int p){return gpio>>p&1;}
extern void setg(uint32_t); inline void gpio_put(int p,int v){setg((gpio&~(1u<<p))|((v?1u:0u)<<p));} inline void gpio_put_masked(uint32_t m,uint32_t v){setg((gpio&~m)|(v&m));} inline void gpio_init_mask(uint32_t){} inline void gpio_clr_mask(uint32_t m){setg(gpio&~m);} inline void gpio_set_dir_out_masked(uint32_t){} inline void busy_wait_us_32(uint32_t u){now_us+=u;}
inline int adc_read(){return 876;} inline void watchdog_enable(int,bool){throw Reboot();}
#define PICO_DEFAULT_LED_PIN 25
#define GPIO_OUT true
#define GPIO_IN false
extern uint32_t dirs; inline void gpio_init(int){} inline void gpio_set_dir(int p,bool o){dirs=(dirs&~(1u<<p))|((o?1u:0u)<<p);}
#define PICO_FLASH_SIZE_BYTES (2*1024*1024)
#define FLASH_SECTOR_SIZE 4096u
#define FLASH_PAGE_SIZE 256u
#define XIP_BASE ((uintptr_t)flash_mem)
#define PICO_OK 0
inline uint32_t save_and_disable_interrupts(){irq_on=false;return 1;} inline void restore_interrupts(uint32_t){irq_on=true;}
void flash_range_erase(uint32_t,size_t); void flash_range_program(uint32_t,const uint8_t*,size_t);
inline void multicore_launch_core1(void(*)()){} inline bool flash_safe_execute_core_init(){return true;} inline void __dmb(){} inline uint32_t get_rand_32(){return 1;}
inline int flash_safe_execute(void(*f)(void*),void*p,uint32_t){irq_on=false;f(p);irq_on=true;return 0;}
struct mutex_t{}; inline void mutex_enter_blocking(mutex_t*){} inline void mutex_exit(mutex_t*){} inline void mutex_init(mutex_t*){}
