#include "fake.hpp"
#include <set>
#include "main_menu.hpp"
#include "board.hpp"
#include "pixel_keys.hpp"
#include "event_dispatcher.hpp"

uint32_t dirs=0; uint64_t now_us=1;uint32_t gpio=0;bool irq_on=true;std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF);uint8_t*flash_mem=F.data();std::deque<Key> keys;std::string screen;
void flash_range_erase(uint32_t o,size_t n){memset(&F[o],0xFF,n);} void flash_range_program(uint32_t o,const uint8_t*d,size_t n){memcpy(&F[o],d,n);} void setg(uint32_t g){gpio=g;}
int bad=0;
#define CHECK(x) do{const bool check_result_=(x);printf("%s  %s\n",check_result_?"PASS":"FAIL",#x);bad+=!check_result_;}while(0)
const int U=Menu::KEY_UP,D=Menu::KEY_DOWN,L=Menu::KEY_LEFT,R=Menu::KEY_RIGHT,PU=Menu::KEY_PAGE_UP,PD=Menu::KEY_PAGE_DOWN,HO=Menu::KEY_HOME,EN=Menu::KEY_END;
std::string at(int r,int c,int k){screen.clear();process_pixel_keys(r,c,k,1);std::string s=pixel_name(r,c);return screen.empty()?s:s+" beep";}
void go(MainMenu&m,const std::string&s){keys.clear();for(char c:s)keys.push_back({(unsigned char)c,(uint64_t)(c=='['||c=='~'||c=='^'?10:200000)});for(size_t i=1;i<keys.size();i++)if(keys[i-1].c=='[')keys[i].wait=10;try{m.event_loop();}catch(Done&){}}
int main(){ using V=board::Version;
 CHECK(board::fitted_pixels().size()==256); CHECK(at(0,0,D)=="B1"&&at(0,0,R)=="A2"&&at(0,0,U)=="A1 beep"&&at(15,15,D)=="P16 beep"&&at(3,4,EN)=="D16"&&at(3,4,HO)=="D1"&&at(3,4,PU)=="A5"&&at(3,4,PD)=="P5");
 board::set_version(V::PROTOTYPE_64); auto P=board::fitted_pixels(); CHECK(P.size()==64);
 std::set<int> cells,want={1,8,9,16,24,25,40,41,56,57,72,73,88,89,104,105,152,153,168,169,184,185,200,201,216,217,232,233,241,248,249,256}; for(int i=113;i<=144;i++)want.insert(i); for(auto p:P)cells.insert(16*p.row+p.col+1); CHECK(cells==want); // list in hardware README
 CHECK(at(0,0,D)=="H1"); CHECK(at(7,0,R)=="H2"); CHECK(at(7,1,U)=="H2 beep"); CHECK(at(7,1,D)=="I2"); CHECK(at(8,1,D)=="I2 beep"); CHECK(at(8,0,D)=="P1");
 CHECK(at(0,0,R)=="A8"&&at(0,8,R)=="A16"&&at(3,7,R)=="D9"&&at(3,8,R)=="D9 beep"&&at(3,7,L)=="D8 beep"&&at(3,7,HO)=="D8"&&at(3,7,EN)=="D9"&&at(7,3,PD)=="I4"&&at(7,3,PU)=="H4"&&at(0,7,PD)=="P8");
 std::set<int> seen={0}; std::vector<int> q={0}; bool ok=true; while(q.size()){int x=q.back();q.pop_back();for(int k:{U,D,L,R,PU,PD,HO,EN}){int r=x/16,c=x%16;process_pixel_keys(r,c,k,1);ok&=board::is_pixel_fitted(r,c);if(seen.insert(16*r+c).second)q.push_back(16*r+c);}} CHECK(ok&&seen.size()==64);
 board::set_version(V::FULL_256); board::select_pixel(2,3); gpio|=3<<16; board::set_version(V::PROTOTYPE_64); CHECK((gpio>>8&255)==0&&(gpio>>16&3)==0); board::select_pixel(7,3); board::set_version(V::PROTOTYPE_64); CHECK((gpio>>8&255)==0x37);
 for(std::string p:{"CE","CS","CD","df","dr"}){ board::set_version(V::PROTOTYPE_64); gpio=0; screen.clear(); MainMenu m; go(m,p+"\x1b[B\x1b[C"); bool h=screen.find("H2")!=std::string::npos&&screen.find("B1")==std::string::npos; printf("%s  menu %s: down, right -> H2\n",h?"PASS":"FAIL",p.c_str()); bad+=!h; }
 board::set_version(V::FULL_256); {MainMenu m; screen.clear(); go(m,"Svq\x17  "); CHECK(screen.find("64 LED (Prototype)")!=std::string::npos);} board::set_version(V::FULL_256); {MainMenu m; CHECK(board::version()==V::PROTOTYPE_64&&board::fitted_pixels().size()==64);}
 CHECK(pixel_name(0,0)=="A1"&&pixel_name(15,15)=="P16");
 printf("%d failures\n",bad); return bad;}
