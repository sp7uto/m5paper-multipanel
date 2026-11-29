#include "reader_epub.h"
#include <zlib.h>
#include <cstdio>
#include <cassert>
#include <fstream>
#include <iterator>
using Bytes=std::vector<uint8_t>;
bool rd(void* ctx,uint32_t off,void* out,size_t n){auto& b=*static_cast<Bytes*>(ctx);if(off>b.size()||n>b.size()-off)return false;memcpy(out,b.data()+off,n);return true;}
bool inflateRaw(const uint8_t* in,size_t n,uint8_t* out,size_t len){z_stream s{};s.next_in=const_cast<Bytef*>(in);s.avail_in=n;s.next_out=out;s.avail_out=len;if(inflateInit2(&s,-MAX_WBITS)!=Z_OK)return false;int r=inflate(&s,Z_FINISH);bool ok=r==Z_STREAM_END&&s.total_out==len&&s.total_in==n;inflateEnd(&s);return ok;}
uint32_t crc(const uint8_t* p,size_t n){return crc32(0,p,n);}
void yieldNow(){}
int main(){
 for(auto name:{"ok","drm","bad-path","bad-xhtml","oversize","bad-crc","truncated"}){
  std::ifstream f(std::string("epub-fixtures/")+name+".epub",std::ios::binary);assert(f);
  Bytes b((std::istreambuf_iterator<char>(f)),{});mp_epub::IO io{&b,rd,malloc,free,inflateRaw,crc,yieldNow};auto r=mp_epub::read(io,b.size());
  if(std::string(name)=="ok"){assert(r.data&&r.chapters==2);std::string text((char*)r.data,r.length);assert(text=="Pierwszy\n\nZażółć gęślą jaźń & Łódź.\n\nA\nB\n\nDrugi\n\nKoniec.");free(r.data);}
  else assert(!r.data&&r.error);
  printf("EPUB_TEST_%s=OK\n",name);
 }
}
