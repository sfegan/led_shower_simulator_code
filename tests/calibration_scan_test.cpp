#include "fake.hpp"
#include <cmath>
#include "main_menu.hpp"
#include "event_dispatcher.hpp"

uint32_t dirs=0; uint64_t now_us=1;uint32_t gpio=0;bool irq_on=true;std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF);uint8_t*flash_mem=F.data();std::deque<Key> keys;std::string screen;
void flash_range_erase(uint32_t o,size_t n){memset(&F[o],0xFF,n);} void flash_range_program(uint32_t o,const uint8_t*d,size_t n){memcpy(&F[o],d,n);}
int dac[4]={90,90,90,90},bad=0; double cc=0;
struct Step{int main;double v,flash;uint64_t on,off;uint64_t flash_t;std::vector<std::pair<uint64_t,uint64_t>> log;int pix;}; std::vector<Step> S; int undriven=0; double pend=0; uint64_t pend_t=0;
double V(){return 10.0*(dac[0]*dac[1]/65536.0+dac[3]/256.0);}
void setg(uint32_t g){auto b=[](uint32_t x,int p){return x>>p&1;}; if(b(g,26))dac[g>>27&3]=g&255; bool e=b(g,16),t=b(g,17),dc=e&&t,dc0=b(gpio,16)&&b(gpio,17);
 if(e&&!t)cc=std::max(cc,V()); if(t&&!b(gpio,17)){pend=cc;pend_t=now_us;cc=0;}
 if(dc&&!dc0){S.push_back({dac[0],V(),pend,now_us,0,pend_t,{},int(g>>8&255)});} if(!dc&&dc0)S.back().off=now_us;
 if(b(g,22)&&!b(gpio,22)){if(!(dirs>>22&1)||!dc)undriven++; if(S.size())S.back().log.push_back({now_us,0});} if(!b(g,22)&&b(gpio,22))S.back().log.back().second=now_us; gpio=g;}
#define CHECK(x) do{const bool check_result_=(x);printf("%s  %s\n",check_result_?"PASS":"FAIL",#x);bad+=!check_result_;}while(0)
void go(MainMenu&m,const std::string&s,uint64_t wait=0,const std::string&after=""){S.clear();gpio=0;undriven=0;keys.clear();for(char c:s)keys.push_back({(unsigned char)c,(uint64_t)(c=='['||c=='B'?10:200000)});if(wait)keys.push_back({'~',wait});for(char c:after)keys.push_back({(unsigned char)c,200000});try{m.event_loop();}catch(Done&){}}
bool near(uint64_t dt,double s){return dt>=s*1e6-1&&dt<=s*1e6+25000;}
bool timing(double on,double off){bool ok=true;for(size_t i=0;i<S.size();i++){ok&=near(S[i].off-S[i].on,on);if(i)ok&=near(S[i].on-S[i-1].off,off);}return ok;}
bool idle(){return (gpio>>16&3)==0&&!(gpio>>22&1)&&!(dirs>>22&1)&&dac[0]==0;}
int main(){
 {MainMenu m; go(m,"CDE",500000000); bool seq=S.size()==256; for(size_t i=0;i<S.size();i++)seq&=S[i].main==(int)i&&S[i].flash==0&&S[i].log.empty()&&std::fabs(S[i].v-(i*128/6553.6+5.46875))<1e-6; CHECK(seq); CHECK(timing(1,0.5)); CHECK(idle());}
 {MainMenu m; go(m,"\x1b[B"); go(m,"CDs64\rt150\rn5\rh.4\ro.2\rl3\rfE",60000000); bool seq=S.size()==52,fl=true,lg=true; for(size_t i=0;i<S.size();i++){seq&=S[i].main==(int)i*5&&dac[1]>=0;fl&=std::fabs(S[i].flash-8.015)<0.01&&S[i].on-S[i].flash_t<100;lg&=S[i].log.size()==3;for(size_t k=0;k<S[i].log.size();k++)lg&=near(S[i].log[k].first-S[i].on,0.4*(0.125+0.25*(k+0.5)))&&near(S[i].log[k].second-S[i].log[k].first,0.01);} CHECK(seq);CHECK(fl);CHECK(lg);CHECK(undriven==0);CHECK(timing(0.4,0.2));CHECK(idle()); if(S.size())printf("     DC on %d us after flash; last step %.3f V\n",(int)(S[0].on-S[0].flash_t),S.back().v);}
 {MainMenu m; go(m,"CDs255\rt100\rh.1\ro.1\rE",90000000); CHECK(!S.empty()&&S.back().v<=11.5&&S.back().v>11.46); CHECK(idle()); printf("     stopped at MAIN=%d, %.3f V\n",S.back().main,S.back().v);}
 {MainMenu m; go(m,"CDl1\rE",0,""); go(m,"CDE",1200000,"sE"); CHECK(S.size()>=1&&idle());}
 {MainMenu m; go(m,"CDl1\rE",1050000,"q"); CHECK(S.size()==1&&idle());}
 // The most pulses allowed: all sent, separate, and in the middle three quarters
 {MainMenu m; go(m,"CDn51\rl25\rE",12000000); bool ok=S.size()==6; for(auto&x:S){ok&=x.log.size()==25;for(size_t k=0;k<x.log.size();k++){ok&=x.log[k].first>=x.on+125000&&x.log[k].second<=x.on+875000+25000;if(k)ok&=x.log[k].first>x.log[k-1].second&&near(x.log[k].first-x.on,0.125+0.03*(k+0.5));}} CHECK(ok);CHECK(timing(1,0.5));}
 {MainMenu m; go(m,"CDl1\rn85\rE",8000000); bool ok=S.size()==4; for(auto&x:S)ok&=x.log.size()==1&&near(x.log[0].first-x.on,0.5); CHECK(ok);}
 {MainMenu m; go(m,"CDl26\rn85\rE",8000000); bool ok=S.size()==4; for(auto&x:S)ok&=x.log.empty(); CHECK(ok);} // too many, so refused
 {MainMenu m; go(m,"CDl25\rh.4\rn85\rE",4000000); bool ok=S.size()==4; for(auto&x:S)ok&=x.log.size()==10; CHECK(ok);} // reduced to fit
 {MainMenu m; go(m,"CDl3\rl0\rn85\rE",8000000); bool ok=S.size()==4; for(auto&x:S)ok&=x.log.empty(); CHECK(ok);}
 {DCCalibrationMenu m; CHECK(m.set_saved_state({70,140,9,2500,500,1,500,1})); CHECK((m.get_saved_state()==std::vector<int32_t>{70,140,9,2500,500,1,1})); CHECK(!m.set_saved_state({70,140,9,2500,500,1}));}
 {MainMenu m; go(m,"CDs70\rn9\rh2.5\rl4\rfq",0,"qS\x17 q"); MainMenu n; screen.clear(); go(n,"CDE",12000000); CHECK(S.size()>=4&&S[1].main==9&&S[1].flash>8&&S[1].log.size()==4&&near(S[1].off-S[1].on,2.5));}
 printf("%d failures\n",bad); return bad;}
