// Each menu must accept only the keys that it shows, and not the one that opens it
#include "fake.hpp"
#include "main_menu.hpp"
uint32_t dirs=0,gpio=0; uint64_t now_us=1; bool irq_on=true; std::deque<Key> keys; std::string screen;
std::vector<uint8_t> F(PICO_FLASH_SIZE_BYTES,0xFF); uint8_t* flash_mem=F.data();
void setg(uint32_t g){gpio=g;} void flash_range_erase(uint32_t,size_t){} void flash_range_program(uint32_t,const uint8_t*,size_t){}
std::string press(const std::string& path, const std::string& key){
  keys.clear(); MainMenu m; for(char c:path)keys.push_back({(unsigned char)c,200000}); keys.push_back({'\x01',200000}); screen.clear();
  size_t start=0; try{m.event_loop();}catch(Done&){} start=screen.size(); keys.clear();
  MainMenu n; for(char c:path+"\x01"+key)keys.push_back({(unsigned char)c,200000}); screen.clear(); try{n.event_loop();}catch(Done&){} return screen.substr(start); }
int main(){ int bad=0;
 // Keys that open the menu, and the single character keys that it shows
 struct M{std::string path,shown;}; const M menus[]={{"","CdpsI"},{"s","vrdcxtlfPq"},{"sP","duxq"},{"C","ESHDq"},{"CE","<S>ZVCWTPKDRAGLmq"},{"CS","<d>PTAq"},
  {"CH","<m>stcghknrlxoEq"},{"CD","stnholfEq"},{"d","frq"},{"df","v<m>s-t+zLq"},{"dr","<s>-o+uhdEq"},{"p","12mbq"},{"p1","pi<m>abstd-f+Eq"},{"p2","/pi<m>abstyljkd-f+Eq"},{"pm","cupo<i>gstEq"},{"pb","<m>stx-f+pnVDEq"}};
 for(auto&m:menus){ std::string wrong,opens;
  if(!m.path.empty()&&m.shown.find(m.path.back())!=std::string::npos)opens="opened by a key that it uses";
  // The menu must be as described above: check that each key is on the screen before a colon
  keys.clear(); {MainMenu x; for(char c:m.path+"~~")keys.push_back({(unsigned char)c,200000}); screen.clear(); try{x.event_loop();}catch(Done&){}}
  std::string labels; size_t top=screen.rfind("+--"); for(size_t p=screen.rfind("| "),i=0;(i=screen.find(" : ",i))!=std::string::npos;i++){size_t b=screen.rfind('H',i-1);(void)p;while(b!=std::string::npos&&b>0&&!isdigit((unsigned char)screen[b-1]))b=screen.rfind('H',b-1);labels+=screen.substr(b+1,i-b-1)+" ";} (void)top;
  for(char c:m.shown)if(labels.find(c)==std::string::npos)wrong+=std::string("not shown:")+c+" ";
  for(int c=' '+1;c<127;c++){ if(c=='$')continue; bool shown=m.shown.find((char)c)!=std::string::npos; std::string out=press(m.path,std::string(1,(char)c));
   // Keys that are not used only beep, other than drawing the heartbeat
   bool ignored=!out.empty()&&out[0]=='\a'; if(ignored&&!shown){} else if(!shown)wrong+=std::string("accepted:")+(char)c+" ";
   else if(ignored&&!(c=='<'||c=='>'||c=='-'||c=='k'||c=='n'||c=='r'||c=='a'||c=='b'||c=='j'||c=='y'||c=='l'))wrong+=std::string("refused:")+(char)c+" "; }
  bool ok=wrong.empty()&&opens.empty(); printf("%s  menu \"%s\" %s%s\n",ok?"PASS":"FAIL",m.path.c_str(),wrong.c_str(),opens.c_str()); bad+=!ok; }
 return bad; }
