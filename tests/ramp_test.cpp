#include "fake.hpp"
#include "main_menu.hpp"
#include "event_dispatcher.hpp"

uint32_t dirs=0; uint64_t now_us=1;uint32_t gpio=0;bool irq_on=true;std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF);uint8_t*flash_mem=F.data();std::deque<Key> keys;std::string screen;
void flash_range_erase(uint32_t,size_t){} void flash_range_program(uint32_t,const uint8_t*,size_t){}
int dac[4]={90,90,90,90}; double vmax=0; int starts=0,early=0,stale=0,maxv=0;
void setg(uint32_t g){ bool e=g>>16&1,e0=gpio>>16&1,t=g>>17&1,t0=gpio>>17&1; if(g>>26&1)dac[g>>27&3]=g&255; if(e&&!e0){starts++; if(!t)early++; if(dac[0])stale++;} if(e&&t){maxv=std::max(maxv,dac[0]);vmax=std::max(vmax,10.0*(dac[0]*dac[1]/65536.0+dac[3]/256.0));} gpio=g;}
int main(){ int bad=0; for(const char*n:{"stop","quit","reboot","natural end"}){ starts=early=stale=maxv=0; keys.clear(); std::string k=n; MainMenu m;
  for(char c:std::string("drs200\ro17\ru1\rh1\rd1\rE"))keys.push_back({(unsigned char)c,200000}); keys.push_back({'x',1500000});
  if(k=="stop")keys.push_back({'E',9}); if(k=="quit")keys.push_back({'Q',9}); if(k=="reboot")for(int i=0;i<14;i++)keys.push_back({2,50000}); if(k=="natural end")keys.push_back({'x',4000000});
  if(k!="reboot"){ if(k=="quit")keys.push_back({'r',200000}); keys.push_back({'E',300000}); keys.push_back({'E',300000}); keys.push_back({' ',200000}); }
  try{m.event_loop();}catch(Done&){}catch(Reboot&){}
  bool ok=!early&&!stale&&dac[0]==0&&(gpio&0x3FFFF)==0&&maxv==255&&dac[1]==200&&dac[3]==17; bad+=!ok;
  printf("%s %-12s starts=%d pixel connected before trigger=%d, with DAC not zero=%d, DAC left at %d, peak %d\n",ok?"PASS":"FAIL",n,starts,early,stale,dac[0],maxv);} for(auto t:{std::make_pair("ds255\ro255\r",1),std::make_pair("ds200\ro200\r",1),std::make_pair("ds200\ro17\r",0)}){ gpio=0;for(int&d:dac)d=0;vmax=0;maxv=0;early=0;keys.clear();MainMenu m; std::string k=t.first; k="dr"+k.substr(1)+"u1\rh1\rd1\rE"; for(char c:k)keys.push_back({(unsigned char)c,200000}); keys.push_back({'x',5000000}); try{m.event_loop();}catch(Done&){}
  bool ok=!early&&dac[0]==0&&(gpio&0x3FFFF)==0&&(t.second?(vmax<=11.5&&vmax>11.46&&maxv<255):maxv==255); bad+=!ok; printf("%s peak MAIN %d, %.3f V\n",ok?"PASS":"FAIL",maxv,vmax);} return bad; }
