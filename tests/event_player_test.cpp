#include "fake_dma.hpp"
#include "event_player.hpp"
#include "board.hpp"
#include <cstdio>
#include <deque>
#include <random>
std::mt19937 gen(1); unsigned rnd(unsigned n){return gen()%n;}
uint32_t board::control_pins(){return 0x1c3fffff;}
DmaHw dma_model; DmaPtr dma_hw; PioHw pio_model; static uint32_t anchor;
template<class T>T*ptr(uint32_t a){return (T*)((uintptr_t(&anchor)&~0xFFFFFFFFull)|a);}
bool busy[3],en[3]; int chain[3]; bool ring[3]; int bits[3]; uint32_t reload[3],left; int trig=-1,trig_delay=0; std::deque<uint32_t> fifo; bool sm=false; uint64_t hold=0; uint32_t expect=0; uint64_t stalls=0,played=0; int errors=0; bool stalled=false,first=true; uint32_t lastid=~0u;
void start(int c){if(!en[c])return;busy[c]=true;if(c==0)left=dma_model.ch[0].transfer_count;}
void done(int c){busy[c]=false;if(chain[c]>=0){trig=chain[c];trig_delay=1+rnd(6);}}
void tick(){
 if(trig>=0&&--trig_delay<=0){int t=trig;trig=-1;start(t);}
 else if(busy[1]&&rnd(3)==0){auto&c=dma_model.ch[1];dma_model.ch[0].transfer_count=*ptr<volatile uint32_t>(c.read_addr);uint32_t m=(1u<<bits[1])-1;c.read_addr=(c.read_addr&~m)|((c.read_addr+4)&m);done(1);}
 else if(busy[2]&&rnd(3)==0){auto&c=dma_model.ch[2];uint32_t v=*ptr<volatile uint32_t>(c.read_addr);uint32_t m=(1u<<bits[2])-1;c.read_addr=(c.read_addr&~m)|((c.read_addr+4)&m);done(2);if(v){dma_model.ch[0].read_addr=v;start(0);}}
 if(busy[0]){if(!left){errors++;puts("zero count");busy[0]=false;return;} if(fifo.size()<8){fifo.push_back(*ptr<uint32_t>(dma_model.ch[0].read_addr));dma_model.ch[0].read_addr+=4;if(!--left)done(0);}}
 if(sm){ if(hold)hold--; else if(fifo.size()>=2){uint32_t id=fifo[0],h=fifo[1];fifo.pop_front();fifo.pop_front(); if(id!=expect){if(errors++<5)printf("expected step %u got %u\n",expect,id);expect=id;} expect++;played++;hold=h+3;stalled=false;} else if(!stalled){stalled=true;stalls++;} } }
void advance(uint64_t n){while(n--)tick();}
void dma_channel_configure(uint c,const dma_channel_config*g,volatile void*,const volatile void*r,uint n,bool){chain[c]=g->chain;ring[c]=g->ring;bits[c]=g->bits;en[c]=true;dma_model.ch[c].read_addr=uint32_t(uintptr_t(r));dma_model.ch[c].transfer_count=n;dma_model.ch[c].al1_ctrl=1;}
bool dma_channel_is_busy(uint c){advance(rnd(8));return busy[c];} void dma_channel_set_read_addr(uint c,const volatile void*r,bool){if(busy[c]||trig==(int)c){errors++;puts("address changed while running");}dma_model.ch[c].read_addr=uint32_t(uintptr_t(r));} void dma_channel_start(uint c){if(busy[0]||busy[1]||busy[2]||trig>=0){errors++;puts("started while running");}start(c);advance(rnd(8));}
void hw_clear_bits(volatile uint32_t*p,uint32_t b){*p&=~b;for(int c=0;c<3;c++)if(p==&dma_model.ch[c].al1_ctrl)en[c]=false;advance(rnd(5));busy[0]=busy[0]&&en[0];busy[1]=busy[1]&&en[1];busy[2]=busy[2]&&en[2];}
void pio_sm_set_enabled(PIO,uint,bool e){sm=e;} void pio_sm_clear_fifos(PIO,uint){fifo.clear();hold=0;}
int main(){ EventPlayer p; int bad=0; uint64_t tot=0,gapt=0; for(int run=0;run<400;run++){ p.start(); expect=0; stalls=0;played=0;stalled=true;fifo.clear(); uint32_t id=0; uint64_t pub=0; int style=run%4; int e0=errors; int maxsteps=style==3?3:60; int maxhold=style==2?400:30;
  for(int it=0;it<1500;it++){ p.poll(); uint32_t*b=p.get_free_buffer(); if(!b){p.idle();continue;} int steps=1+rnd(maxsteps); for(int i=0;i<steps;i++){b[2*i]=id++;b[2*i+1]=rnd(maxhold);} 
    advance(style==0?rnd(50):style==1?rnd(4000):style==2?rnd(3000):rnd(300)); if(rnd(100)==0)advance(50000); p.play_buffer(2*steps,steps); pub+=steps; }
  for(int i=0;i<200;i++){p.poll();advance(2000);} bool ok=errors==e0&&played==pub&&expect==id; // all played, in order
  uint32_t ne=p.num_events(); ok&=ne==pub; ok&=style==2||p.num_gaps()<=stalls; tot+=played;gapt+=p.num_gaps();
  // now stop at a random moment while busy
  for(int i=0;i<30;i++){uint32_t*b=p.get_free_buffer();if(b){for(int k=0;k<20;k++){b[2*k]=id++;b[2*k+1]=20;}advance(rnd(500));p.play_buffer(40,20);}p.poll();} p.stop(); uint64_t pl=played; advance(20000); ok&=played==pl&&!busy[0]&&!busy[1]&&!busy[2]&&errors==e0;
  if(!ok){if(bad++<5)printf("FAIL run %d style %d: played %llu of %llu, events %u, gaps %u, stalls %llu, errors %d\n",run,style,(unsigned long long)played,(unsigned long long)pub,ne,p.num_gaps(),(unsigned long long)stalls,errors-e0);} }
 printf("%s  DMA model: 400 runs, %llu steps in order, %llu gaps recovered\n",bad?"FAIL":"PASS",(unsigned long long)tot,(unsigned long long)gapt); return bad!=0; }
