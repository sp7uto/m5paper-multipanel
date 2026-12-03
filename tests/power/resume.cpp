#include "pocket_resume.h"
#include <cassert>
#include <cstdio>
using namespace mp_resume;
int main(){
 uint8_t bytes[Size];State out,s;
 assert(encode(s,bytes)&&decode(bytes,Size,out)&&out.view==View::Home);
 s.view=View::Network;assert(encode(s,bytes)&&decode(bytes,Size,out)&&out.view==View::Network);
 s.view=View::Reader;s.identity[0]=1;s.offset=123;s.portrait=true;s.full=true;strcpy(s.path,"/multipanel/books/test.epub");
 assert(encode(s,bytes)&&decode(bytes,Size,out)&&out.offset==123&&out.full&&out.portrait&&!strcmp(out.path,s.path));
 assert(matchReader(out,s.identity,0,124,true));
 assert(!matchReader(out,s.identity,0,123,true));
 assert(!matchReader(out,s.identity,124,300,true));
 assert(!matchReader(out,s.identity,0,300,false));
 uint8_t other[32]={2};assert(!matchReader(out,other,0,300,true));
 for(size_t i=0;i<Size;++i){bytes[i]^=1;assert(!decode(bytes,Size,out));bytes[i]^=1;}
 assert(!decode(bytes,Size-1,out));
 assert(!decode(nullptr,Size,out));
 const char* invalid[]={"","/","relative","/a/../b","/a/./b","/a//b","/a/","/a:foo","/a /b"};
 for(auto path:invalid){strcpy(s.path,path);assert(!encode(s,bytes));}
 memset(s.path,'x',sizeof(s.path));assert(!encode(s,bytes));
 s.path[0]='/';s.path[PathMax]=0;assert(encode(s,bytes)&&decode(bytes,Size,out)&&strlen(out.path)==PathMax);
 memset(s.identity,0,32);assert(!encode(s,bytes));
 s=State{};s.view=View(99);assert(!encode(s,bytes));
 s=State{};s.offset=1;assert(!encode(s,bytes));
 s=State{};assert(encode(s,bytes));bytes[45]=1;put32(bytes+Size-4,crc(bytes,Size-4));assert(!decode(bytes,Size,out));
 puts("POCKET_RESUME_TESTS=OK");
}
