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
 for(auto name:{"ok","epub2-flags0816","drm","bad-path","bad-xhtml","oversize","bad-crc","truncated","flag-mismatch","flag-encrypted","flag-patched","flag-strong-encryption","flags-bad-crc"}){
  std::ifstream f(std::string("epub-fixtures/")+name+".epub",std::ios::binary);assert(f);
  Bytes b((std::istreambuf_iterator<char>(f)),{});mp_epub::IO io{&b,rd,malloc,free,inflateRaw,crc,yieldNow};auto r=mp_epub::read(io,b.size());
  if(std::string(name)=="ok"||std::string(name)=="epub2-flags0816"){assert(r.data&&r.chapters==2);std::string text((char*)r.data,r.length);assert(text=="Pierwszy\n\nZażółć gęślą jaźń & Łódź.\n\nA\nB\n\nDrugi\n\nKoniec.");assert(r.navigation&&r.navigation->chapters==2&&r.navigation->toc==2);free(r.navigation);free(r.data);}
  else assert(!r.data&&r.error);
  printf("EPUB_TEST_%s=OK\n",name);
 }
 for(auto name:{"nav","ncx","ncx-flags0816"}){
  std::ifstream f(std::string("epub-fixtures/")+name+".epub",std::ios::binary);assert(f);
  Bytes b((std::istreambuf_iterator<char>(f)),{});mp_epub::IO io{&b,rd,malloc,free,inflateRaw,crc,yieldNow};auto r=mp_epub::read(io,b.size());
  assert(r.data&&r.navigation);auto& n=*r.navigation;std::string text((char*)r.data,r.length);
  assert(n.toc==3&&n.entry[1].depth==1&&n.entry[0].depth==0&&n.entry[2].depth==0);
  assert(text.substr(n.entry[1].offset,6)=="Sekcja"&&text.substr(n.entry[2].offset,7)=="Przypis");
  assert(n.links==3&&n.link[0].target==n.entry[2].offset&&n.link[1].target==n.entry[0].offset&&n.link[2].target==n.entry[1].offset);
  free(r.navigation);free(r.data);printf("EPUB_NAV_%s=OK\n",name);
 }
 for(auto name:{"cover3","cover2","cover-missing","cover-external","cover-duplicate","cover-invalid","cover-large","cover-crc","ok","drm"}){
  std::ifstream f(std::string("epub-fixtures/")+name+".epub",std::ios::binary);assert(f);
  Bytes b((std::istreambuf_iterator<char>(f)),{});mp_epub::IO io{&b,rd,malloc,free,inflateRaw,crc,yieldNow};
  mp_epub::Buffer cover(io);auto format=mp_epub::readCover(io,b.size(),cover);
  bool expected=std::string(name)=="cover3"||std::string(name)=="cover2";
  if(expected){assert(format==mp_epub::CoverFormat::Png&&cover.n>=33&&memchr(cover.p,0,cover.n));}
  else assert(format==mp_epub::CoverFormat::None);
  auto r=mp_epub::read(io,b.size());
  if(std::string(name)=="drm")assert(!r.data);else assert(r.data&&r.chapters==2);
  free(r.data);free(r.navigation);
  printf("EPUB_COVER_%s=OK\n",name);
 }
}
