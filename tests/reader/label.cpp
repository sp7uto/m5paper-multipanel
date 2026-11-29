#include "reader_label.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace mp_reader_label;
int main(){
 const auto* data=reinterpret_cast<const uint8_t*>(u8"ĄĆĘŁŃÓŚŹŻąćęłńóśźż");
 const uint32_t expected[]={0x104,0x106,0x118,0x141,0x143,0xd3,0x15a,0x179,0x17b,0x105,0x107,0x119,0x142,0x144,0xf3,0x15b,0x17a,0x17c};
 uint32_t n=strlen(reinterpret_cast<const char*>(data)),at=0;
 for(auto cp:expected)assert(decode(data,at,n)==cp);
 assert(at==n);
 auto width=[](uint32_t cp){return cp==0x2026?3:2;};
 auto all=fit(data,n,36,width);assert(all.end==n&&!all.ellipsis);
 auto shortLabel=fit(data,n,9,width);assert(shortLabel.end==6&&shortLabel.ellipsis);
 auto tiny=fit(data,n,2,width);assert(tiny.end==0&&!tiny.ellipsis);
 const uint8_t broken[]={0xc4,'A',0xe2,0x82};
 at=0;assert(decode(broken,at,4)==0xfffd&&at==1);
 assert(decode(broken,at,4)=='A');assert(decode(broken,at,4)==0xfffd&&at==4);
 puts("READER_UNICODE_LABEL_TESTS_OK=1");
}
