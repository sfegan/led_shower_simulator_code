// Files of calibration coefficients, their menu, and the '$' key in all menus
#include <cmath>
#include "fake.hpp"
#include "calibration_table.hpp"
#include "main_menu.hpp"
uint32_t dirs=0,gpio=0; uint64_t now_us=1; bool irq_on=true; std::deque<Key> keys; std::string screen;
std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF); uint8_t* flash_mem=F.data(); int erases=0;
void setg(uint32_t g){gpio=g;}
void flash_range_erase(uint32_t o,size_t n){erases++;memset(&F[o],0xFF,n);} void flash_range_program(uint32_t o,const uint8_t*d,size_t n){for(size_t i=0;i<n;i++)F[o+i]&=d[i];}
int bad=0;
#define CHECK(x) do{const bool check_result_=(x);printf("%s  %s\n",check_result_?"PASS":"FAIL",#x);bad+=!check_result_;}while(0)

std::string error(const std::string& s){CalibrationFileReader r;for(char c:s)r.add(c);bool ok=r.finish();if(ok!=r.error().empty())return "INCONSISTENT";return r.error();}
bool refused(const std::string& s,const std::string& why){auto e=error(s);if(e.size()>74||e.find(why)==std::string::npos){printf("     got: %s\n",e.c_str());return false;}return true;}
bool seen(const std::string&s){return screen.find(s)!=std::string::npos;}
// Keys are pressed slowly, and pastes arrive quickly
void type(const std::string&s){for(char c:s)keys.push_back({(unsigned char)c,200000});}
void paste(const std::string&s){for(size_t i=0;i<s.size();i++)keys.push_back({(unsigned char)s[i],i?10u:200000u});}
void run(Menu&m){screen.clear();try{m.event_loop();}catch(Done&){} CHECK(keys.empty());}

int main(){
 const std::string T=" delay_calib_table\n";
 CHECK(error(T+"A1 0.75\nP16\t-1.5\nh9,2\n\n# comment\nB2 -.0004 # small\nend 4 ")=="");
 CHECK(error(" delay_calib_table\r\nA1 1\r\nend 1\r\n")==""); CHECK(error(" delay_calib_table\rA1 1\rend 1\r\r")=="");
 CHECK(refused("","Line 1:")); CHECK(refused("\n delay_calib_table\nA1 1\nend 1 ","Line 1:")); CHECK(refused(" other\nA1 1\nend 1 ","unknown table"));
 CHECK(refused(T+"A1 1\nA2 2\n","Line 4: incomplete")); CHECK(refused(T+"A1 1\nend 2 ","Line 3: end says 2")); CHECK(refused(T+"end 0 ","no pixels")); CHECK(refused(T+"A1 1\nend 1\nA2 1\n","Line 4: nothing"));
 for(auto s:{"Q1","A0","A17","A","1A","A1x","A-1","A 1 2","\x01\x02""5"})CHECK(!error(T+s+" 1\nend 1 ").empty());
 CHECK(refused(T+"A1 1\r\nend 1 ","")&&refused(T+"A1 1\r\nZ1 1\r\nend 2 ","Line 3: unknown pixel \"Z1\""));
 CHECK(refused(T+"A1 1\na1 2\nend 2 ","twice")); CHECK(refused(T+"A1 0,75\nend 1 ","Line 2: must be a pixel")); CHECK(refused(T+"A1 1..2\nend 1 ","not a number")); CHECK(refused(T+"A1 nan\nend 1 ","not a number"));
 CHECK(refused(T+"A1 20.1\nend 1 ","not between")); CHECK(refused(T+"A1 -1e30\nend 1 ","not between")); CHECK(refused(T+std::string(100000,'x')+"\nend 1 ","Line 2: line is too long")); CHECK(refused(T+"abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz\nend 1 ",""));

 // All values survive being written and read
 CalibrationTable t,u; auto&v=t.values(Coefficient::DELAY_OFFSET); for(int i=0;i<256;i++)v[i]=(i*7919)%40001-20000; v[3]=-1;v[4]=-20000;v[5]=20000;
 std::string file; for(auto&l:t.file_lines(Coefficient::DELAY_OFFSET))file+=l+"\n"; file.pop_back();
 CHECK(file.front()=='$'&&file.back()=='$'&&std::count(file.begin(),file.end(),'$')==2);
 {CalibrationFileReader r; for(char c:file.substr(1,file.size()-2))r.add(c); CHECK(r.finish()&&r.num_pixels()==256&&r.min_value()==-20000&&r.max_value()==20000); r.copy_to(u); CHECK(u.values(Coefficient::DELAY_OFFSET)==v);}
 {CalibrationTable w; CHECK(w.set_saved_state(t.get_saved_state())&&w.values(Coefficient::DELAY_OFFSET)==v); auto s=t.get_saved_state(); s[9]=20001; CHECK(!w.set_saved_state(s)); s.pop_back(); CHECK(!w.set_saved_state(s)&&!w.set_saved_state({})&&!w.set_saved_state(std::vector<int32_t>(512)));}
 std::string crfile; for(char c:file+"\n")crfile+=c=='\n'?'\r':c; // As sent by a terminal

 // A paste does nothing in any menu, nor while a value is typed, a popup is open, or a file is shown
 for(std::string open:{"","S","C","CE","CS","CH","CD","CC","d","df","dr","p","p1","p2","pM","pB","Sd","CCd-1","CCX","p1f20"}){
  for(auto&p:{crfile,file+"\n",file+"\r\n"}){ MainMenu m; type(open); size_t n=erases; auto g=gpio; paste(p); type("\x0c"); run(m);
   bool ok=seen("All input is ignored until $ is pressed")&&erases==(int)n&&gpio==g; if(!ok){printf("FAIL paste in \"%s\"\n",open.c_str());bad++;} } }
 {MainMenu m; type("$dr\x02\x02\x02\x1b\x03\x0cq$C~"); run(m); CHECK(!seen("Single channel")&&!seen("Hold ctrl-b")&&seen("Calibration coefficients"));}
 {MainMenu m; type("p1f5"); paste(crfile); type("0\r~"); run(m); CHECK(seen("50.0"));} // Entry continues afterwards

 // Menu
 const std::string right="\x1b[C";
 {MainMenu m; type("CCd-1.25\r"); run(m); CHECK(seen("CHANGED, not saved")&&seen("-1.250"));}
 {MainMenu m; type("CCd1.25\rqC\x17"); type(" "); run(m); CHECK(seen("Calibration coefficients saved to flash"));}
 {MainMenu m; type("CCd30\r"); run(m); CHECK(seen("1.250")&&!seen("CHANGED"));} // Loaded, and too large a value refused
 {MainMenu m; type("CCd3\rqqS\x17 q"); run(m);} {MainMenu m; type("CC~"); run(m); CHECK(seen("1.250")&&!seen("3.000"));} // Not saved from another menu
 {MainMenu m; type("CCU"); paste(crfile); type(" \x17"); type(" "); run(m); CHECK(seen("256 pixels, from -20.000 to 20.000 ns")&&seen("File accepted")&&seen("saved to flash")&&!seen("ignored"));}
 {MainMenu m; type("CCX"); run(m); std::string x; for(char c:screen)if(c!='\r')x+=c; CHECK(x.find(file)!=std::string::npos);}
 {MainMenu m; std::string b=crfile; b[60]='?'; type("CCU"); paste(b); type(" "); run(m); CHECK(seen("REFUSED")&&!seen("CHANGED")&&seen("Line"));}
 {MainMenu m; type("CCU"); paste("junk\r$ delay_calib_table\rA1 5\rend 1 $\r"); type(" "); run(m); CHECK(seen("1 pixels, from 5.000")&&seen("CHANGED"));}
 {MainMenu m; type("CCUqd2\r"); run(m); CHECK(seen("2.000"));}
 printf("%d failures\n",bad); return bad; }
