#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace mp_resume {
// Explicit wire format; no compiler padding or unbounded strings.
constexpr size_t PathMax=240, Size=286;
enum class View:uint8_t { Home=0, Network=3, Reader=11 };
struct State {
 View view=View::Home;
 bool portrait=false,full=false;
 uint32_t offset=0;
 uint8_t identity[32]={};
 char path[PathMax+1]={};
};
inline uint32_t get32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline void put32(uint8_t* p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=uint8_t(v>>(8*i));}
inline uint32_t crc(const uint8_t* p,size_t n){
 uint32_t c=0xffffffffu;
 for(size_t i=0;i<n;++i){c^=p[i];for(unsigned j=0;j<8;++j)c=(c>>1)^((c&1)?0xedb88320u:0);}
 return ~c;
}
inline bool validPath(const char* p,size_t n){
 if(n<2||n>PathMax||p[0]!='/'||p[n-1]=='/')return false;
 size_t start=1;
 for(size_t i=1;i<=n;++i){
  if(i==n||p[i]=='/'){
   if(i==start||p[i-1]=='.'||p[i-1]==' ')return false;
   start=i+1;
  }else{
   unsigned char c=p[i];if(c<32||c==127||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;
  }
 }
 return true;
}
inline bool valid(const State& s){
 size_t n=0;while(n<=PathMax&&s.path[n])++n;
 if(n>PathMax)return false;
 if(s.view==View::Reader){
  bool identity=false;for(auto b:s.identity)if(b)identity=true;
  return identity&&validPath(s.path,n);
 }
 if(s.view!=View::Home&&s.view!=View::Network)return false;
 if(n||s.portrait||s.full||s.offset)return false;
 for(auto b:s.identity)if(b)return false;
 return true;
}
inline bool encode(const State& s,uint8_t (&out)[Size]){
 if(!valid(s))return false;
 memset(out,0,Size);memcpy(out,"MPR1",4);
 out[4]=uint8_t(s.view);out[5]=(s.portrait?1:0)|(s.full?2:0);
 put32(out+6,s.offset);memcpy(out+10,s.identity,32);
 memcpy(out+42,s.path,strlen(s.path));
 put32(out+Size-4,crc(out,Size-4));return true;
}
inline bool decode(const uint8_t* in,size_t n,State& out){
 if(!in||n!=Size||memcmp(in,"MPR1",4)||in[5]>3||get32(in+Size-4)!=crc(in,Size-4))return false;
 State s;s.view=View(in[4]);s.portrait=in[5]&1;s.full=in[5]&2;s.offset=get32(in+6);
 memcpy(s.identity,in+10,32);memcpy(s.path,in+42,PathMax);
 s.path[PathMax]=0;
 if(!valid(s))return false;
 // Canonical record: no nonzero bytes after first NUL in path.
 uint8_t check[Size];if(!encode(s,check)||memcmp(check,in,Size))return false;
 out=s;return true;
}
inline bool matchReader(const State& s,const uint8_t* identity,uint32_t first,uint32_t length,bool boundary){
 return s.view==View::Reader&&identity&&memcmp(s.identity,identity,32)==0&&s.offset>=first&&s.offset<length&&boundary;
}
}
