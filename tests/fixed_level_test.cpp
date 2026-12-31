#include "fake.hpp"
#include <cmath>
#include "main_menu.hpp"
#include "event_dispatcher.hpp"

uint32_t dirs=0; uint64_t now_us=1;uint32_t gpio=0;bool irq_on=true;std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF);uint8_t*flash_mem=F.data();std::deque<Key> keys;std::string screen;
void flash_range_erase(uint32_t o,size_t n){memset(&F[o],0xFF,n);} void flash_range_program(uint32_t o,const uint8_t*d,size_t n){memcpy(&F[o],d,n);}
int dac[4]={90,90,90,90},early=0,moved=0,dips=0; double vmax=0; bool dip_watch=false; bool arm=false; int bad=0;
double V(){return 10.0*(dac[0]*dac[1]/65536.0+dac[3]/256.0);}
void setg(uint32_t g){bool e=g>>16&1,e0=gpio>>16&1,t=g>>17&1; if(g>>26&1)dac[g>>27&3]=g&255; if(e&&!t)early++; if(e&&e0&&((g^gpio)&0xFF00))moved++; if(e){vmax=std::max(vmax,V()); if(arm&&dac[0]==0)dips++;} gpio=g;}
#define CHECK(x) do{const bool check_result_=(x);printf("%s  %s\n",check_result_?"PASS":"FAIL",#x);bad+=!check_result_;}while(0)
bool lit(){return (gpio>>16&3)==3;} int row(){return gpio>>8&15;} int col(){return gpio>>12&15;}
void go(MainMenu&m,const std::string&s){keys.clear();for(char c:s)keys.push_back({(unsigned char)c,(uint64_t)(c=='['||c=='A'||c=='B'||c=='C'?10:200000)});try{m.event_loop();}catch(Done&){}}
int main(){
 {MainMenu m; go(m,"dfL"); CHECK(lit()&&std::fabs(V()-5.469)<1e-3);} 
 {gpio=0; MainMenu m; go(m,"dfLv8.2\r"); CHECK(lit()&&std::fabs(V()-8.2)<0.0098); printf("     8.2 V requested, DACs give %.3f V\n",V());}
 {gpio=0; MainMenu m; dips=0; dip_watch=false; go(m,"dfv8\rL>>>>"); int d=dac[0]; CHECK(lit()&&d>4);}
 {gpio=0; MainMenu m; go(m,"dfLv12\r"); CHECK(lit()&&std::fabs(V()-5.469)<1e-3); }
 {gpio=0; MainMenu m; go(m,"dfLs255\rv11.5\r"); CHECK(V()<=11.5&&V()>11.46);} 
 {gpio=0; MainMenu m; go(m,"dfLt255\rs255\rm255\r"+std::string(40,'>')+std::string(40,'+')); CHECK(V()<=11.5);}
 {gpio=0; MainMenu m; go(m,"dfLs0\rv5.47\rm255\rv.\r"); CHECK(lit()&&V()<5.5);}
 {gpio=0; MainMenu m; go(m,"dfLv7\r\x1b[B\x1b[C\x1b[C"); CHECK(lit()&&row()==1&&col()==2&&std::fabs(V()-7)<0.0098);}
 {gpio=0; MainMenu m; go(m,"dfLv7\rq"); CHECK((gpio>>16&3)==0&&dac[0]==0);}
 {gpio=0; MainMenu m; keys.clear(); for(char c:std::string("dfLv7\r"))keys.push_back({c,200000}); for(int i=0;i<14;i++)keys.push_back({2,50000}); bool rb=false; try{m.event_loop();}catch(Done&){}catch(Reboot&){rb=true;} CHECK(rb&&(gpio>>16&3)==0);}
 {gpio=0; MainMenu m; int e=early; go(m,"CeVT"); printf("     engineering menu alone adds %d\n",early-e); early=e; go(m,"df"); CHECK((gpio>>16&3)==0);}
 {gpio=0; MainMenu m; go(m,"dft150\rs64\rm100\rL\x17L\x17 qq"); MainMenu n; go(n,"dfL"); CHECK(lit()&&dac[0]==100&&dac[1]==64&&dac[3]==150);}
 {gpio=0; F.assign(F.size(),0xFF); MainMenu m; go(m,"dfm50\rL"); CHECK(lit()&&dac[0]==50); dips=0; dip_watch=true; keys.clear(); for(char c:std::string("dfm50\rL>><v7\r"))keys.push_back({c,200000}); dip_watch=false; struct W{}; gpio=0; MainMenu k; for(int i=0;i<6;i++){} try{ std::deque<Key> all=keys; keys.assign(all.begin(),all.end()); extern bool arm; arm=true; k.event_loop(); }catch(Done&){} CHECK(dips==0&&lit()); }
 CHECK(early==0); CHECK(moved==0); printf("     highest voltage applied %.3f V\n",vmax); CHECK(vmax<=11.5);
 printf("%d failures\n",bad); return bad; }
