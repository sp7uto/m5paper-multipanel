#pragma once
#include <stdint.h>
#include <string.h>
#include "reader_label.h"
namespace mp_reader_tools {
constexpr unsigned MarkMax=32, QueryMax=64, HitMax=256;
struct Marks{uint32_t version,count;uint8_t identity[32];uint32_t offsets[MarkMax];};
static inline void init(Marks& m,const uint8_t* id){memset(&m,0,sizeof(m));m.version=1;memcpy(m.identity,id,32);}
template<class Boundary> static inline bool valid(const Marks& m,const uint8_t* id,Boundary boundary){
 if(m.version!=1||m.count>MarkMax||memcmp(m.identity,id,32))return false;
 for(unsigned i=0;i<m.count;i++)if(!boundary(m.offsets[i])||(i&&m.offsets[i]<=m.offsets[i-1]))return false;
 return true;
}
// Returns insertion index, including existing duplicate. -1 means full.
static inline int add(Marks& m,uint32_t pos){
 unsigned i=0;while(i<m.count&&m.offsets[i]<pos)i++;
 if(i<m.count&&m.offsets[i]==pos)return int(i);
 if(m.count>=MarkMax)return -1;
 memmove(m.offsets+i+1,m.offsets+i,(m.count-i)*sizeof(uint32_t));m.offsets[i]=pos;m.count++;return int(i);
}
static inline bool remove(Marks& m,unsigned i){
 if(i>=m.count)return false;memmove(m.offsets+i,m.offsets+i+1,(m.count-i-1)*sizeof(uint32_t));m.offsets[--m.count]=0;return true;
}
static inline uint32_t fold(uint32_t cp){
 if(cp>='A'&&cp<='Z')return cp+32;
 if((cp>=0xc0&&cp<=0xd6)||(cp>=0xd8&&cp<=0xde))return cp+32;
 switch(cp){case 0x104:case 0x106:case 0x118:case 0x141:case 0x143:case 0x15a:case 0x179:case 0x17b:return cp+1;default:return cp;}
}
static inline bool space(uint32_t cp){return cp==' '||cp==9||cp==10||cp==13||cp==160;}
struct Hit{uint32_t begin,end;};
struct Results{unsigned count;bool more;Hit hit[HitMax];};
struct Pattern{unsigned count;uint32_t cp[QueryMax];unsigned prefix[QueryMax];};
static inline bool prepare(Pattern& p,const uint8_t* q,uint32_t len){
 p.count=0;bool pending=false;
 for(uint32_t at=0;at<len;){uint32_t cp=mp_reader_label::decode(q,at,len);
  if(cp==0xfffd||cp==0)return false;
  if(space(cp)){pending=p.count>0;continue;}
  if(pending){if(p.count==QueryMax)return false;p.cp[p.count++]=' ';pending=false;}
  if(p.count==QueryMax)return false;p.cp[p.count++]=fold(cp);
 }
 if(!p.count)return false;p.prefix[0]=0;
 for(unsigned i=1,j=0;i<p.count;i++){while(j&&p.cp[i]!=p.cp[j])j=p.prefix[j-1];if(p.cp[i]==p.cp[j])j++;p.prefix[i]=j;}
 return true;
}
template<class Yield> static inline void find(const uint8_t* text,uint32_t first,uint32_t len,const Pattern& p,Results& out,Yield yield){
 out.count=0;out.more=false;if(!p.count||p.count>QueryMax)return;
 uint32_t starts[QueryMax];unsigned seq=0,j=0,steps=0;
 for(uint32_t at=first;at<len;){
  uint32_t begin=at,cp=mp_reader_label::decode(text,at,len);
  if(space(cp)){cp=' ';while(at<len){uint32_t next=at;if(!space(mp_reader_label::decode(text,next,len)))break;at=next;if(++steps%2048==0)yield();}}
  cp=fold(cp);starts[seq%QueryMax]=begin;seq++;
  while(j&&cp!=p.cp[j])j=p.prefix[j-1];if(cp==p.cp[j])j++;
  if(j==p.count){if(out.count==HitMax){out.more=true;return;}out.hit[out.count++]={starts[(seq-p.count)%QueryMax],at};j=p.prefix[j-1];}
  if(++steps%2048==0)yield();
 }
}
static inline int next(const Results& r,uint32_t pos){for(unsigned i=0;i<r.count;i++)if(r.hit[i].begin>pos)return int(i);return -1;}
static inline int previous(const Results& r,uint32_t pos){for(unsigned i=r.count;i>0;i--)if(r.hit[i-1].begin<pos)return int(i-1);return -1;}
}
