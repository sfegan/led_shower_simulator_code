// Plays sequences from EventSequenceBuilder into an independent model of the board and checks timing rules
#include "event_sequence.hpp"
#include "random.hpp"
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>
#include <algorithm>
int bad=0;
#define CHECK(x) do{const bool r_=(x);printf("%s  %s\n",r_?"PASS":"FAIL",#x);bad+=!r_;}while(0)
bool b(uint32_t g,int p){return g>>p&1;}
struct Board{ uint32_t g=0; double t=0; int dac=0; double dac_t=-1e9; int dl[256]={},sh[256]={}; double dl_t[256]; double cc_int[256]; bool charged[256]={}; double en_t=0,dis_t=-1e9,trig_t=-1e9,trig_lo=-1e9,addr_t=-1e9,clk_t=-1e9,data_t=-1e9,e_t=-1e9; double charge_first=0; int err=0; std::string why;
 struct Out{double t;std::map<int,std::pair<int,int>> px;double hold;}; std::vector<Out> out;
 Board(){for(double&x:dl_t)x=-1e9;}
 void fail(const char*w){if(!err++)why=w;}
 void set(uint32_t n){ uint32_t d=n^g; const double ns=1e-9*(1-1e-6);
  if(n>>27||(n>>21&1)||(n>>22&15))fail("unexpected pin"); 
  int px=16*(n>>8&15)+(n>>12&15);
  if(d&0xFF00){addr_t=t;if(b(g,16)||b(n,16)||b(g,18)||b(n,18)||b(g,20)||b(n,20))fail("address changed while active");if(t-dis_t<400*ns)fail("address changed before disconnected");}
  if(d&0xFF){data_t=t;if(b(g,26)||b(n,26))fail("data changed during write");}
  if(b(d,26)){ if(b(n,26)){if(t-data_t<50*ns)fail("dac setup");if(b(n,16))fail("dac while charging");if(t-dis_t<400*ns)fail("dac before disconnected");}else{dac=g&255;dac_t=t;} }
  if(b(d,16)){ if(b(n,16)){ if(b(n,17)||t-trig_lo<(100-1)*ns)fail("charge during trigger");if(t-addr_t<50*ns)fail("addr setup");if(t-dac_t<1900*ns)fail("dac settle");en_t=t;int q=px;if(charged[q])fail("charged twice");cc_int[q]=dac;charged[q]=true;} else {if(t-en_t<900*ns)fail("charge time");dis_t=t;} }
  if(b(d,20)){ if(b(n,20)){if(t-addr_t<50*ns||b(n,18))fail("E setup");sh[px]=dl[px];}else{if(t-clk_t<30*ns)fail("E hold");dl[px]=sh[px]&255;dl_t[px]=t;} e_t=t; }
  if(b(d,18)){ if(b(n,18)){if(t-data_s<30*ns)fail("D setup");if(t-clk_t<50*ns)fail("clk low");if(b(n,20))sh[px]=(sh[px]<<1|b(n,19));}else if(t-clk_t<50*ns)fail("clk high"); if(b(d,19))fail("data with clk"); clk_t=t; }
  if(b(d,19))data_s=t;
  if(b(d,17)){ if(b(n,17)){ if(t-dis_t<500*ns)fail("trigger before disconnected"); if(b(n,16))fail("DC"); Out o{t,{},0}; for(int i=0;i<256;i++)if(charged[i]){if(t-dl_t[i]<50000*ns)fail("delay settle");o.px[i]={(int)cc_int[i],dl[i]};charged[i]=false;} out.push_back(o);trig_t=t;} else {if(t-trig_t<99*ns)fail("trigger width");trig_lo=t;} }
  g=n; }
 double data_s=-1e9;
};
const double CLK[2]={125e6,150e6};
int main(){
 for(double clk:CLK)for(int n:{1,2,5}) for(int mode=0;mode<8;mode++){ bool ri=mode&1,rd=mode&2,fast=mode&4; RandomGenerator r(99+mode); EventSequenceBuilder sb(clk); sb.reset(0,0); uint64_t mi=sb.min_interval(EventCost{unsigned(n),ri,ri?unsigned(n-1):0,rd?unsigned(n):0}); Board bd; std::vector<uint32_t> buf(4096); std::vector<Event> evs; bool cap=true; double maxerr=0; uint64_t tick=0; std::vector<uint64_t> trig;
  for(int k=0;k<1500;k++){ Event e; e.interval=fast?mi:mi+r.next_below(100000); std::vector<int> used; for(int j=0;j<n;j++){int p;do p=r.next_below(256);while(std::count(used.begin(),used.end(),p));used.push_back(p);e.flashes.push_back({uint8_t(p/16),uint8_t(p%16),uint8_t(ri?r.next_below(256):77),uint8_t(rd?r.next_below(256):0)});}
   size_t w=sb.append(e,buf.data()); cap&=w<=sb.max_words(n)&&w%2==0; for(size_t i=0;i<w;i+=2){ if(b(buf[i],17)&&!b(bd.g,17))trig.push_back(tick); bd.t=tick/clk; bd.set(buf[i]); tick+=uint64_t(buf[i+1])+4; } evs.push_back(e);} 
  bool ok=cap&&!bd.err&&bd.out.size()==evs.size()&&bd.g==0; bool exact=true; for(size_t i=0;i<evs.size()&&ok;i++){ std::map<int,std::pair<int,int>> want; for(auto&f:evs[i].flashes)want[16*f.row+f.col]={f.intensity,f.delay}; ok&=want==bd.out[i].px; if(i){uint64_t dt=trig[i]-trig[i-1]; exact&=(i==1||true)&&dt==evs[i].interval;} }
  if(!(ok&&exact)||(clk==125e6&&!(mode&4))||n<3) if(clk==125e6||!(ok&&exact)) printf("%s  %d pixel%s%s%s%s: min interval %.2f us = %.0f kHz %s\n",ok&&exact?"PASS":"FAIL",n,n>1?"s":"",ri?", random intensity":"",rd?", random delay":"",fast?", at maximum rate":"",mi/clk*1e6,clk/mi/1e3,bd.why.c_str()); bad+=!(ok&&exact); }
 {EventSequenceBuilder sb(125000000); sb.reset(0,0); uint32_t buf[200]; Event e; e.interval=40000000000ull; e.flashes={{0,0,5,0}}; size_t w=sb.append(e,buf); uint64_t s=0; for(size_t i=0;i<w;i+=2)s+=uint64_t(buf[i+1])+4; CHECK(s==40000000000ull&&w<=sb.max_words(1)); }
 // SPI clock: independent model of board checks times, and values must arrive
 for(double clk:CLK)for(uint32_t khz:{300,1000,2000,5000,6000,7000,8000,9000,10000}){
  board::EventTimings tm; tm.spi_clock_khz=khz; EventSequenceBuilder sb(clk,tm); sb.reset(0,0); RandomGenerator r(khz); Board bd; std::vector<uint32_t> buf(4096); uint64_t tick=0,last=0,shortest=~0ull,trig=0; bool ok=true; uint64_t mi=sb.min_interval(EventCost{2,false,0,2});
  for(int k=0;k<300;k++){ Event e; e.interval=mi; int p=r.next_below(256),q=(p+1+r.next_below(255))%256; std::map<int,std::pair<int,int>> want; for(int x:{p,q}){int d=(bd.dl[x]+1+r.next_below(255))%256; e.flashes.push_back({uint8_t(x/16),uint8_t(x%16),0,uint8_t(d)}); want[x]={0,d};}
   size_t w=sb.append(e,buf.data()); for(size_t i=0;i<w;i+=2){ if(b(buf[i],18)&&!b(bd.g,18)){if(last)shortest=std::min(shortest,tick-last);last=tick;} if(b(buf[i],17)&&!b(bd.g,17)){ok&=!trig||tick-trig==mi;trig=tick;} bd.t=tick/clk; bd.set(buf[i]); tick+=uint64_t(buf[i+1])+4; } ok&=bd.out.back().px==want; }
  double f=clk/shortest/1e3; uint32_t pd=SerialTiming(khz,clk).period(); ok&=!bd.err&&pd==shortest&&f<=khz*1.000001&&(khz>8000||clk/(pd-1)/1e3>khz); printf("%s  SPI clock %u kHz: %.0f kHz at %.0f MHz %s\n",ok?"PASS":"FAIL",khz,f,clk/1e6,bd.why.c_str()); bad+=!ok; }
 // random numbers
 RandomGenerator r(12345); ExponentialDistribution ex; const int N=2000000; double s1=0,s2=0,s3=0,mx=0; std::vector<int> h(40); double lo=9; for(int i=0;i<N;i++){double x=ex.next(r)/double(1<<27);s1+=x;s2+=x*x;s3+=x*x*x;mx=std::max(mx,x);lo=std::min(lo,x);if(x<10)h[int(x*4)]++;}
 double chi=0; for(int i=0;i<40;i++){double p=N*(std::exp(-i/4.)-std::exp(-(i+1)/4.));chi+=(h[i]-p)*(h[i]-p)/p;} printf("     exponential: mean %.4f, <x2> %.4f (2), <x3> %.3f (6), min %.1e max %.1f, chi2 %.1f/40\n",s1/N,s2/N,s3/N,lo,mx,chi); CHECK(std::fabs(s1/N-1)<.003&&std::fabs(s2/N-2)<.02&&chi<75&&chi>15);
 for(auto rg:{std::make_pair(0,255),std::make_pair(100,199),std::make_pair(7,7),std::make_pair(3,5)}){ByteDistribution d;d.set_uniform(rg.first,rg.second);std::vector<int> c(256);for(int i=0;i<N;i++)c[d.next(r)]++;int n=rg.second-rg.first+1;double x=0;bool in=true;for(int i=0;i<256;i++)if(i>=rg.first&&i<=rg.second){double p=double(N)/n;x+=(c[i]-p)*(c[i]-p)/p;}else in&=c[i]==0; bool ok=in&&x<n+5*std::sqrt(2.*n)+5; printf("%s  uniform %d-%d chi2 %.1f/%d\n",ok?"PASS":"FAIL",rg.first,rg.second,x,n-1);bad+=!ok;}
 for(int sd:{1,2,3,4}){r.set_seed(sd);ByteDistribution d;std::vector<float> w(256);double sw=0;for(int i=0;i<256;i++)sw+=w[i]=i<20?0:std::pow(i,-2.);d.set_weights(w);std::vector<int> c(256);for(int i=0;i<N;i++)c[d.next(r)]++;double x=0;int n=0;for(int i=20;i<256;i++){double p=N*w[i]/sw;x+=(c[i]-p)*(c[i]-p)/p;n++;} printf("     power law chi2 %.1f/%d\n",x,n-1); CHECK(x<n+5*std::sqrt(2.*n)&&c[19]==0);}
 {std::vector<int> c(64);for(int i=0;i<N;i++)c[r.next_below(64)]++;double x=0;for(int k:c)x+=(k-N/64.)*(k-N/64.)/(N/64.);CHECK(x<130);}
 printf("%d failures\n",bad); return bad!=0; }

// Needed by the simulated SDK, but not used here
#include "fake.hpp"
uint32_t dirs = 0;
uint64_t now_us = 1;
uint32_t gpio = 0;
bool irq_on = true;
std::deque<Key> keys;
std::string screen;
uint8_t* flash_mem = nullptr;
void flash_range_erase(uint32_t, size_t) { }
void flash_range_program(uint32_t, const uint8_t*, size_t) { }
void setg(uint32_t g) { gpio = g; }
