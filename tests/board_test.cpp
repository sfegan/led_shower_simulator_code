#include "fake.hpp"
#include "flasher.hpp"
#include "board.hpp"
#include "main_menu.hpp"
#include "event_dispatcher.hpp"

uint32_t dirs=0; uint64_t now_us=1;uint32_t gpio=0;bool irq_on=true;std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF);uint8_t*flash_mem=F.data();std::deque<Key> keys;std::string screen;
void flash_range_erase(uint32_t,size_t){} void flash_range_program(uint32_t,const uint8_t*,size_t){}
int order=0; bool fall=false; int bad=0;
struct Chip{bool e=0,c=0;uint8_t sh=0,val=0xA7;}; Chip ch[16][16]; int dac[4]={91,92,93,94};
void eval(uint32_t g){ int ar=g>>8&15,ac=g>>12&15; bool ck=g>>18&1,d=g>>19&1,ce=g>>20&1,all=g>>21&1;
 for(int r=0;r<16;r++)for(int c=0;c<16;c++){Chip&x=ch[r][c]; bool re=r==ar||all, k=ck&&re, e=(c==ac&&ce)||all, dd=d&&re;
  if(e&&!x.e)x.sh=x.val; bool edge=fall?(!k&&x.c):(k&&!x.c); if(edge&&(e||x.e))x.sh=x.sh<<1|dd; if(!e&&x.e)x.val=x.sh; x.e=e;x.c=k;}
 if(g>>26&1)dac[g>>27&3]=g&255; }
void setg(uint32_t g){ uint32_t row=0xF00,col=0xF000; if(((g^gpio)&row)&&((g^gpio)&col)) eval((gpio&~(order?col:row))|(g&(order?col:row))); 
 eval(g); gpio=g; }
#define CHECK(x) do{const bool check_result_=(x);printf("%s  %s\n",check_result_?"PASS":"FAIL",#x);bad+=!check_result_;}while(0)
int main(){
 for(fall=false;;fall=true){ for(order=0;order<2;order++){ gpio=0; for(auto&r:ch)for(auto&c:r)c=Chip(); int wrong=0,others=0; unsigned seed=1;
   for(int n=0;n<2000;n++){ seed=seed*1103515245+12345; int r=seed>>16&15,c=seed>>20&15,v=seed>>8&255; if(n%3==0)board::select_pixel(seed>>24&15,seed>>28&15);
     uint8_t b[16][16];for(int i=0;i<256;i++)b[i/16][i%16]=ch[i/16][i%16].val; board::program_delay(r,c,v);
     for(int i=0;i<256;i++){int x=i/16,y=i%16; if(x==r&&y==c)wrong+=ch[x][y].val!=v; else others+=ch[x][y].val!=b[x][y];}}
   printf("clock edge %s, %s decoder slower: 2000 programmed, %d wrong, %d other pixels corrupted\n",fall?"falling":"rising ",order?"row":"col",wrong,others); bad+=wrong+others; } if(fall)break; }
 for(auto&r:ch)for(auto&c:r)c=Chip(); fall=false; gpio=0; board::init(); auto all0=[&]{for(auto&r:ch)for(auto&c:r)if(c.val)return false;return true;};
 CHECK(all0()); CHECK(dac[0]==0&&dac[1]==0&&dac[3]==0); CHECK(gpio==0); CHECK(now_us>100000);
 auto run=[&](std::string s){keys.clear();for(char c:s)keys.push_back({(unsigned char)c,200000});MainMenu m;try{m.event_loop();}catch(Done&){}};
 run("CEm  \x0c qq"); CHECK(screen.find("27.1")!=std::string::npos); CHECK(screen.find("847")==std::string::npos);
 run("CES200\rVTWqSd99\rPqqi  "); CHECK(all0()&&dac[0]==0&&dac[1]==0&&dac[3]==0&&gpio==0); CHECK(screen.find("Board reinitialised")!=std::string::npos);
 run("CEG"); CHECK((gpio>>22&1)&&(dirs>>22&1)); run("CEGG"); 
 run("CEqq"); gpio=0; dirs=0; run("CEGG"); CHECK(!(gpio>>22&1)&&!(dirs>>22&1)); run("CEGqE"); CHECK(gpio>>22&1); run("CEGqE"); run("i  "); CHECK(!(gpio>>22&1)&&!(dirs>>22&1));
 printf("%d failures\n",bad);
 return bad!=0; }
