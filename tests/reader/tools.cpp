#include "reader_tools.h"
#include <cassert>
#include <cstdio>
#include <string>
using namespace mp_reader_tools;
int main(){
 uint8_t id[32]={1};Marks m;init(m,id);auto boundary=[](uint32_t p){return p<1000&&p%2==0;};
 assert(valid(m,id,boundary));assert(add(m,30)==0);assert(add(m,10)==0);assert(add(m,30)==1&&m.count==2);assert(valid(m,id,boundary));
 assert(remove(m,0)&&m.count==1&&m.offsets[0]==30);assert(!remove(m,1));
 for(unsigned i=0;i<31;i++)assert(add(m,100+2*i)>=0);
 assert(m.count==MarkMax&&add(m,2)==-1&&add(m,30)==0);assert(valid(m,id,boundary));uint8_t wrong[32]={2};assert(!valid(m,wrong,boundary));
 m.offsets[1]=m.offsets[0];assert(!valid(m,id,boundary));
 Pattern p;Results r;auto prep=[&](const std::string& q){return prepare(p,(const uint8_t*)q.data(),q.size());};
 auto search=[&](const std::string& t){find((const uint8_t*)t.data(),0,t.size(),p,r,[](){});};
 assert(prep(u8"  ŁÓDŹ  "));std::string t=u8"lodz Łódź ŁÓDŹ łódź";search(t);assert(r.count==3&&!r.more);
 for(unsigned i=0;i<r.count;i++)assert(r.hit[i].end-r.hit[i].begin==7); // 3 accented two-byte letters plus d
 assert(next(r,r.hit[0].begin)==1&&previous(r,r.hit[2].begin)==1);
 assert(prep(u8"gęślą jaźń"));search(u8"GĘŚLĄ \n\tJAŹŃ!");assert(r.count==1&&r.hit[0].begin==0);
 assert(prep("aba"));search("ababa");assert(r.count==2&&r.hit[1].begin==2);
 assert(prep("a"));search(std::string(300,'a'));assert(r.count==HitMax&&r.more);search(std::string(HitMax,'a'));assert(r.count==HitMax&&!r.more);
 assert(!prep(" \t "));assert(!prep(std::string(65,'x')));assert(prep(std::string(64,'x')));search(std::string(65,'x'));assert(r.count==2);
 assert(prep("z"));search("nothing");assert(r.count==0&&!r.more);
 puts("READER_BOOKMARK_SEARCH_TESTS_OK=1");
}
