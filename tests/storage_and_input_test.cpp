#include <cmath>
#include "fake.hpp"
#include "main_menu.hpp"
#include "input_menu.hpp"
#include "event_dispatcher.hpp"
uint32_t dirs=0; uint64_t now_us=1; uint32_t gpio=0; bool irq_on=true; int erases=0; uint32_t gpio_at_erase=0;
std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF); uint8_t* flash_mem=F.data(); std::deque<Key> keys; std::string screen; bool powercut=false;
int bad=0; 
#define CHECK(x) do{const bool check_result_=(x);printf("%s  %s\n",check_result_?"PASS":"FAIL",#x);bad+=!check_result_;}while(0)
void flash_range_erase(uint32_t o,size_t n){ if(irq_on||o%4096||n%4096||o+n>F.size()-4096){puts("FAIL unsafe erase");bad++;} gpio_at_erase=gpio;erases++; memset(&F[o],0xFF,n); if(powercut)throw Done();}
void flash_range_program(uint32_t o,const uint8_t*d,size_t n){ if(irq_on||o%256||n%256){puts("FAIL unsafe program");bad++;} for(size_t i=0;i<n;i++)F[o+i]&=d[i];}

void type(const std::string&s,uint64_t gap=200000){for(char c:s)keys.push_back({(unsigned char)c,gap});}
void run(Menu&m){try{m.event_loop();}catch(Done&){} }
struct R:RowAndColumnGetter{int row()override{return 0;}int col()override{return 0;}};
std::string entry(ValidInput v,const std::string&s){InplaceInputMenu m(1,1,6,v);int rc;absolute_time_t t=0;for(char c:s)m.process_key_press(c,1,rc,{},t);return m.get_value();}
struct S:SavedStateSupplierConsumer{std::vector<int32_t> v;std::vector<int32_t> get_saved_state()override{return v;}bool set_saved_state(const std::vector<int32_t>&s)override{v=s;return true;}int32_t get_version()override{return 1;}int32_t get_supplier_id()override{return 7;}};
int main(){
 for(auto s:{"0","5","-5","10","-10","100","105","-105"})CHECK(entry(VI_INTEGER,s)==s);
 CHECK(entry(VI_INTEGER,"05")=="0"); CHECK(entry(VI_INTEGER,"-0")=="-");
 for(auto s:{"5","2M","2.5k","0.5M",".5M","200k","10"})CHECK(entry(VI_FREQUENCY,s)==s); CHECK(entry(VI_FREQUENCY,"kM2k3Mm")=="2k"); CHECK(entry(VI_FREQUENCY,".k5m")==".5"); CHECK(entry(VI_FREQUENCY,"00.1")=="0.1");
 for(auto s:{"5","10u","10m","500n","0.5m"})CHECK(entry(VI_TIME,s)==s); CHECK(entry(VI_TIME,"mk1kM0u5n")=="10u");
 {float x=0;for(auto p:{std::make_pair("2.5M",2.5e6f),std::make_pair("200k",2e5f),std::make_pair("7",7.f),std::make_pair("10m",1e-2f),std::make_pair("10u",1e-5f),std::make_pair("500n",5e-7f)})CHECK(InplaceInputMenu::parse_suffixed_value(p.first,x)&&std::fabs(x/p.second-1)<1e-6);CHECK(!InplaceInputMenu::parse_suffixed_value("k",x)&&!InplaceInputMenu::parse_suffixed_value("",x)&&!InplaceInputMenu::parse_suffixed_value(".m",x));}
 float f=1;int i=1; CHECK(!InplaceInputMenu::parse_value(".",f)); CHECK(!InplaceInputMenu::parse_value("-",i)); CHECK(!InplaceInputMenu::parse_value("99999999999",i)); CHECK(InplaceInputMenu::parse_value("2.5",f)&&f==2.5f);
 { MainMenu m; CHECK(!m.load_state()); 
   type("drs200\ro17\ru.\ru2.5\rh10\rd1.2\r"); gpio|=1<<16|1<<17; type("\x17 Qq"); type("\x17"); type("drE"); type(" "); 
   run(m); }
 CHECK(erases==1); CHECK((gpio_at_erase&(3u<<16))==0); CHECK(screen.find("Settings of this menu saved to flash")!=std::string::npos);
 auto rec=[&](MainMenu&m){return m.load_state();};
 screen.clear(); keys.clear(); gpio=0;
 { MainMenu m; CHECK(rec(m)); type("dr"); type("\x0c"); type("\x0c"); run(m); 
   CHECK(screen.find("200")!=std::string::npos); CHECK(screen.find("2.500")!=std::string::npos); CHECK(screen.find("10.00")!=std::string::npos); CHECK(screen.find("1.200")!=std::string::npos);}
 // running ramp: quit, natural end, reboot
 for(int k=0;k<3;k++){ gpio=0; keys.clear(); MainMenu m; type("drE"); keys.push_back({'x',1000000}); bool on=false,rb=false;
   if(k==0)type("Q"); if(k==1)keys.push_back({'x',20000000}); if(k==2)for(int j=0;j<14;j++)keys.push_back({2,50000});
   uint32_t dummy=0;(void)dummy; { std::deque<Key> rest(keys.begin()+4,keys.end()); keys.resize(4); try{m.event_loop();}catch(Done&){} on=gpio>>16&1; (void)rest;}
   CHECK(on);
   gpio=0; keys.clear(); type("drE"); keys.push_back({'x',1000000}); if(k==0)type("Q"); if(k==1)keys.push_back({'x',20000000}); if(k==2)for(int j=0;j<14;j++)keys.push_back({2,50000});
   MainMenu m2; try{m2.event_loop();}catch(Done&){}catch(Reboot&){rb=true;}
   printf("     case %d gpio=%08x\n",k,gpio); CHECK((gpio&0x3FFFF)==0); CHECK(rb==(k==2)); }
 // store tests
 F.assign(F.size(),0xFF); flash_mem=F.data(); S s; SavedStateManager a(1,1200),b(2,1000,a.region_size()); a.add_saved_state_supplier(&s); S sb; b.add_saved_state_supplier(&sb);
 s.v.assign(1024,5); CHECK(a.save_state()); sb.v={42}; CHECK(b.save_state()); s.v.assign(1024,6); CHECK(a.save_state()); s.v.clear(); CHECK(a.load_state()&&s.v.size()==1024&&s.v[1023]==6);
 s.v.assign(1024,9); powercut=true; try{a.save_state();}catch(Done&){irq_on=true;} powercut=false; s.v.clear(); CHECK(a.load_state()&&s.v[0]==6);
 sb.v.clear(); CHECK(b.load_state()&&sb.v[0]==42);
 for(int k=0;k<9;k++){s.v={k};CHECK(a.save_state());} s.v.clear(); CHECK(a.load_state()&&s.v[0]==8);
 { // Saving one changes neither the others nor what is not known to this program
   struct S2:S{int id;S2(int i):id(i){}int32_t get_supplier_id()override{return id;}}; S2 x(11),y(12),z(13),w(14); const char*err=nullptr; CHECK(!x.save_this_state(err)&&*err);
   F.assign(F.size(),0xFF); flash_mem=F.data();
   {SavedStateManager m(5); m.add_saved_state_supplier(&x); m.add_saved_state_supplier(&y); m.add_saved_state_supplier(&z); x.v={1,2};y.v={3};z.v={}; CHECK(m.save_state());}
   {SavedStateManager m(5); m.add_saved_state_supplier(&x); m.add_saved_state_supplier(&y); m.add_saved_state_supplier(&w); x.v={7};y.v={8,9,10};w.v={4}; CHECK(y.save_this_state(err)&&!*err); CHECK(w.save_this_state(err)); CHECK(y.save_this_state(err));}
   SavedStateManager m(5); for(S*p:{(S*)&x,(S*)&y,(S*)&z,(S*)&w}){m.add_saved_state_supplier(p);p->v={99};} CHECK(m.load_state()); CHECK((x.v==std::vector<int32_t>{1,2})&&(y.v==std::vector<int32_t>{8,9,10})&&z.v.empty()&&w.v==std::vector<int32_t>{4});
   y.v.assign(5000,1); CHECK(!y.save_this_state(err)&&*err); CHECK(m.load_state()&&y.v.size()==3);
   F.assign(F.size(),0xFF); flash_mem=F.data(); x.v={6}; CHECK(x.save_this_state(err)); x.v.clear(); CHECK(m.load_state()&&x.v[0]==6); }
 for(int k=0;k<2;k++){s.v={8};CHECK(a.save_state());}
 size_t o=F.size()-4096-a.region_size(); for(size_t off:{(size_t)0,a.region_size()/2})F[o+off+32]^=1; CHECK(!a.load_state()); printf("     %s\n",a.last_error());
 s.v.assign(5000,1); int e=erases; CHECK(!a.save_state()&&erases==e); printf("     %s\n",a.last_error());
 printf("%d failures\n",bad); return bad; }
void setg(uint32_t g){gpio=g;}
