#pragma once
#include <cstdint>
#include <cstddef>
#include <initializer_list>
#include <iterator>
typedef unsigned uint;
void advance(uint64_t ticks); unsigned rnd(unsigned n);
struct Ch{ volatile uint32_t read_addr,write_addr,transfer_count,al1_ctrl,al3_read_addr_trig; }; struct DmaHw{Ch ch[12];volatile uint32_t abort;}; extern DmaHw dma_model; 
struct DmaPtr{DmaHw*operator->(){return &dma_model;}}; extern DmaPtr dma_hw;
struct dma_channel_config{int chain=-1;bool ring=false;int bits=0;};
inline uint dma_claim_unused_channel(bool){static uint n=0;return n++;}
inline dma_channel_config dma_channel_get_default_config(uint){return {};}
inline void channel_config_set_dreq(dma_channel_config*,uint){} inline void channel_config_set_chain_to(dma_channel_config*c,uint x){c->chain=x;} inline void channel_config_set_ring(dma_channel_config*c,bool w,uint b){c->ring=!w;c->bits=b;}
void dma_channel_configure(uint ch,const dma_channel_config*,volatile void*w,const volatile void*r,uint n,bool);
bool dma_channel_is_busy(uint); void dma_channel_set_read_addr(uint,const volatile void*,bool); void dma_channel_start(uint);
void hw_clear_bits(volatile uint32_t*,uint32_t);
#define DMA_CH0_CTRL_TRIG_EN_BITS 1u
inline void tight_loop_contents(){advance(1);}
inline void busy_wait_us_32(uint32_t us){advance(125*us);} inline void __dmb(){advance(rnd(6));}
// Bits are cleared by writing ones to them
struct Fdebug{uint32_t bits=0;void operator=(uint32_t v){bits&=~v;} operator uint32_t(){advance(1+rnd(4));return bits;}};
#define PIO_FDEBUG_TXSTALL_LSB 24
struct PioHw{volatile uint32_t txf[4];Fdebug fdebug;}; typedef PioHw*PIO; extern PioHw pio_model; 
#define pio0 (&pio_model)
struct pio_sm_config{}; enum{PIO_FIFO_JOIN_TX}; enum{GPIO_FUNC_SIO}; enum{clk_sys};
inline uint32_t clock_get_hz(int){return 125000000;}
inline int event_player_program=0; inline pio_sm_config event_player_program_get_default_config(uint){return {};}
inline uint pio_add_program(PIO,const int*){return 0;} inline uint pio_claim_unused_sm(PIO,bool){return 0;} inline uint pio_get_dreq(PIO,uint,bool){return 0;}
inline void sm_config_set_out_pins(pio_sm_config*,uint,uint){} inline void sm_config_set_out_shift(pio_sm_config*,bool,bool,uint){} inline void sm_config_set_fifo_join(pio_sm_config*,int){}
inline void pio_sm_init(PIO,uint,uint,const pio_sm_config*){} inline void pio_sm_set_pins_with_mask(PIO,uint,uint32_t,uint32_t){} inline void pio_sm_set_pindirs_with_mask(PIO,uint,uint32_t,uint32_t){} inline void pio_gpio_init(PIO,uint){}
void pio_sm_set_enabled(PIO,uint,bool); void pio_sm_clear_fifos(PIO,uint);
inline void gpio_clr_mask(uint32_t){} inline void gpio_set_function(uint,int){}
