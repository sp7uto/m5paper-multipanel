#pragma once
// Bounded read-only EPUB subset. No extraction to filesystem, external URLs,
// entity expansion, scripting or network access. All large buffers use IO.alloc.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <algorithm>
namespace mp_epub {
static constexpr uint32_t ArchiveMax=16*1024*1024, EntryMax=512*1024, TextMax=2*1024*1024, DirectoryMax=512*1024;
static constexpr unsigned EntryCountMax=1024, SpineMax=256;
struct IO {
 void* ctx;
 bool (*read)(void*,uint32_t,void*,size_t);
 void* (*alloc)(size_t);
 void (*release)(void*);
 bool (*inflate)(const uint8_t*,size_t,uint8_t*,size_t);
 uint32_t (*crc)(const uint8_t*,size_t);
 void (*yield)();
};
struct Buffer {
 const IO& io;uint8_t* p=nullptr;size_t n=0;
 explicit Buffer(const IO& x):io(x){}
 ~Buffer(){if(p)io.release(p);}
 Buffer(const Buffer&)=delete;Buffer& operator=(const Buffer&)=delete;
 bool make(size_t size){if(p)io.release(p);p=nullptr;n=0;if(!size)return false;p=(uint8_t*)io.alloc(size);if(!p)return false;n=size;return true;}
 uint8_t* take(){auto q=p;p=nullptr;n=0;return q;}
};
static inline uint16_t u16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
static inline uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
static inline bool range(uint32_t off,uint32_t len,uint32_t end){return off<=end&&len<=end-off;}
static inline bool ws(char c){return c==' '||c=='\r'||c=='\n'||c=='\t';}
static inline std::string local(std::string n){auto p=n.rfind(':');if(p!=std::string::npos)n.erase(0,p+1);for(char& c:n)if(c>='A'&&c<='Z')c+=32;return n;}
static inline bool validName(const std::string& p){
 if(p.empty()||p.size()>240||p.front()=='/'||p.back()=='/')return false;
 size_t at=0;
 while(at<p.size()){size_t end=p.find('/',at);if(end==std::string::npos)end=p.size();auto part=p.substr(at,end-at);if(part.empty()||part=="."||part=="..")return false;
  for(unsigned char c:part)if(c<32||c==127||c=='\\'||c==':')return false;at=end+1;}
 return true;
}
static inline int hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
static inline bool resolve(const std::string& base,const std::string& href,std::string& out){
 std::string p;auto fragment=href.find('#');size_t end=fragment==std::string::npos?href.size():fragment;
 for(size_t i=0;i<end;i++){char c=href[i];if(c=='%'){if(i+2>=end)return false;int a=hex(href[++i]),b=hex(href[++i]);if(a<0||b<0)return false;c=char(a*16+b);}if(!c||c=='\\'||c==':'||c=='?')return false;p+=c;}
 if(p.empty()||p.front()=='/'||p.size()>240)return false;
 auto slash=base.rfind('/');std::string joined=slash==std::string::npos?p:base.substr(0,slash+1)+p;
 std::vector<std::string> parts;size_t at=0;
 while(at<=joined.size()){
  size_t e=joined.find('/',at);if(e==std::string::npos)e=joined.size();std::string part=joined.substr(at,e-at);
  if(part==".."){if(parts.empty())return false;parts.pop_back();}
  else if(part!="."&&!part.empty())parts.push_back(part);
  else if(part.empty())return false;
  if(e==joined.size())break;at=e+1;
 }
 out.clear();for(const auto& part:parts){if(!out.empty())out+='/';out+=part;}return validName(out);
}
struct Zip {
 const IO& io;uint32_t size,cdOff=0;unsigned count=0;Buffer cd;
 Zip(const IO& x,uint32_t n):io(x),size(n),cd(x){}
 bool open(){
  if(size<22||size>ArchiveMax)return false;
  Buffer tail(io);uint32_t n=std::min(size,65557u);if(!tail.make(n)||!io.read(io.ctx,size-n,tail.p,n))return false;
  int e=int(n)-22;
  for(;e>=0;e--)if(u32(tail.p+e)==0x06054b50&&unsigned(e)+22+u16(tail.p+e+20)==n)break;
  if(e<0)return false;const uint8_t* p=tail.p+e;
  if(u16(p+4)||u16(p+6)||u16(p+8)!=u16(p+10))return false;
  count=u16(p+10);uint32_t len=u32(p+12);cdOff=u32(p+16);
  if(!count||count>EntryCountMax||!len||len>DirectoryMax||!range(cdOff,len,size-n+e)||cdOff+len!=size-n+e)return false;
  if(!cd.make(len)||!io.read(io.ctx,cdOff,cd.p,len))return false;
  uint32_t at=0;
  for(unsigned i=0;i<count;i++){if(!range(at,46,len)||u32(cd.p+at)!=0x02014b50)return false;const uint8_t* q=cd.p+at;uint32_t next=46u+u16(q+28)+u16(q+30)+u16(q+32);
   if(!range(at,next,len)||!u16(q+28)||u16(q+34)||u32(q+20)==0xffffffff||u32(q+24)==0xffffffff||u32(q+42)==0xffffffff)return false;at+=next;}
  return at==len;
 }
 const uint8_t* find(const std::string& name,bool& duplicate)const{
  const uint8_t* hit=nullptr;duplicate=false;uint32_t at=0;
  for(unsigned i=0;i<count;i++){const uint8_t* p=cd.p+at;unsigned len=u16(p+28);
   if(len==name.size()&&!memcmp(p+46,name.data(),len)){if(hit){duplicate=true;return nullptr;}hit=p;}
   at+=46u+len+u16(p+30)+u16(p+32);}
  return hit;
 }
 bool has(const std::string& name)const{bool dup;auto p=find(name,dup);return p||dup;}
 bool extract(const std::string& name,Buffer& out){
  bool dup;const uint8_t* p=find(name,dup);if(!p||!validName(name))return false;
  uint16_t flags=u16(p+8),method=u16(p+10);uint32_t packed=u32(p+20),plain=u32(p+24),off=u32(p+42);
  // ZIP stored or raw DEFLATE, optional data descriptor, UTF-8 names.
  if((flags&~uint16_t(0x080e))||(method!=0&&method!=8)||!plain||plain>EntryMax||!packed||packed>EntryMax||!range(off,30,cdOff))return false;
  uint8_t localHead[30];if(!io.read(io.ctx,off,localHead,30)||u32(localHead)!=0x04034b50||u16(localHead+6)!=flags||u16(localHead+8)!=method||u16(localHead+26)!=name.size())return false;
  if(!(flags&8)&&(u32(localHead+14)!=u32(p+16)||u32(localHead+18)!=packed||u32(localHead+22)!=plain))return false;
  uint32_t header=30u+u16(localHead+26)+u16(localHead+28);if(!range(off,header,cdOff)||!range(off+header,packed,cdOff))return false;
  char localName[240];if(!io.read(io.ctx,off+30,localName,name.size())||memcmp(localName,name.data(),name.size()))return false;
  if(!out.make(plain+1))return false;
  if(method==0){if(packed!=plain||!io.read(io.ctx,off+header,out.p,plain))return false;}
  else{Buffer compressed(io);if(!compressed.make(packed)||!io.read(io.ctx,off+header,compressed.p,packed)||!io.inflate(compressed.p,packed,out.p,plain))return false;}
  if(io.crc(out.p,plain)!=u32(p+16)||memchr(out.p,0,plain))return false;
  out.p[plain]=0;out.n=plain;io.yield();return true;
 }
};
static inline bool appendCp(std::string& out,uint32_t cp){
 if(!cp||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||(cp<32&&cp!=9&&cp!=10&&cp!=13))return false;
 if(cp<128)out+=char(cp);
 else if(cp<2048){out+=char(0xc0|(cp>>6));out+=char(0x80|(cp&63));}
 else if(cp<65536){out+=char(0xe0|(cp>>12));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}
 else{out+=char(0xf0|(cp>>18));out+=char(0x80|((cp>>12)&63));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}
 return true;
}
static inline bool entity(const char* p,size_t n,std::string& out){
 std::string x(p,n);if(x=="amp")out+='&';else if(x=="lt")out+='<';else if(x=="gt")out+='>';else if(x=="quot")out+='"';else if(x=="apos")out+='\'';else if(x=="nbsp")out+=' ';
 else if(x=="ndash")return appendCp(out,0x2013);else if(x=="mdash")return appendCp(out,0x2014);else if(x=="hellip")return appendCp(out,0x2026);
 else if(x=="ldquo")return appendCp(out,0x201c);else if(x=="rdquo")return appendCp(out,0x201d);else if(x=="lsquo")return appendCp(out,0x2018);else if(x=="rsquo")return appendCp(out,0x2019);
 else if(x=="bdquo")return appendCp(out,0x201e);else if(x=="laquo")return appendCp(out,0xab);else if(x=="raquo")return appendCp(out,0xbb);
 else if(x.size()>1&&x[0]=='#'){
  size_t i=1;unsigned base=10;if(i<x.size()&&(x[i]=='x'||x[i]=='X')){base=16;i++;}
  if(i==x.size())return false;uint32_t cp=0;for(;i<x.size();i++){int d=hex(x[i]);if(d<0||unsigned(d)>=base||cp>(0x10ffff-d)/base)return false;cp=cp*base+d;}
  return appendCp(out,cp);
 }else return false;return true;
}
struct Attr{std::string key,value;};
struct Event{
 enum Kind{Start,End,Text,Done,Error} kind=Error;
 std::string name;std::vector<Attr> attrs;const char* text=nullptr;size_t len=0;bool self=false,cdata=false;
 std::string get(const char* key)const{for(const auto& a:attrs)if(a.key==key)return a.value;return "";}
};
// Strict bounded tokenization; no DTD subset or external entities. Text is a span,
// not a heap allocation. Namespace prefixes ignored for element names only.
struct XML{
 const char* p;size_t n,at=0;
 XML(const Buffer& b):p((const char*)b.p),n(b.n){if(n>=3&&!memcmp(p,"\xef\xbb\xbf",3))at=3;}
 bool starts(const char* s)const{size_t k=strlen(s);return k<=n-at&&!memcmp(p+at,s,k);}
 bool skip(const char* ending){const char* q=strstr(p+at,ending);if(!q||size_t(q-p)>=n)return false;at=q-p+strlen(ending);return at<=n;}
 void space(){while(at<n&&ws(p[at]))at++;}
 bool name(std::string& out){size_t b=at;while(at<n){unsigned char c=p[at];if(!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&!(c>='0'&&c<='9')&&c!='_'&&c!='-'&&c!='.'&&c!=':')break;at++;if(at-b>96)return false;}if(at==b)return false;out.assign(p+b,at-b);return true;}
 Event next(){
  Event e;
  while(at<n){
   if(p[at]!='<'){size_t b=at;while(at<n&&p[at]!='<')at++;e.kind=Event::Text;e.text=p+b;e.len=at-b;return e;}
   if(starts("<!--")){at+=4;if(!skip("-->"))return e;continue;}
   if(starts("<?")){at+=2;if(!skip("?>"))return e;continue;}
   if(starts("<![CDATA[")){at+=9;size_t b=at;if(!skip("]]>"))return e;e.kind=Event::Text;e.text=p+b;e.len=at-b-3;e.cdata=true;return e;}
   if(starts("<!DOCTYPE")){at+=9;char quote=0;bool closed=false;size_t begin=at;
    while(at<n&&at-begin<2048){char c=p[at++];if(quote){if(c==quote)quote=0;}else if(c=='"'||c=='\'')quote=c;else if(c=='[')return e;else if(c=='>'){closed=true;break;}}
    if(!closed)return e;continue;
   }
   at++;bool end=at<n&&p[at]=='/';if(end)at++;
   if(!name(e.name))return e;e.name=local(e.name);space();
   if(end){if(at>=n||p[at++]!='>')return e;e.kind=Event::End;return e;}
   while(at<n){
    if(p[at]=='>'){at++;e.kind=Event::Start;return e;}
    if(p[at]=='/'&&at+1<n&&p[at+1]=='>'){at+=2;e.self=true;e.kind=Event::Start;return e;}
    Attr a;if(e.attrs.size()>=32||!name(a.key))return e;space();if(at>=n||p[at++]!='=')return e;space();if(at>=n||(p[at]!='"'&&p[at]!='\''))return e;char q=p[at++];
    while(at<n&&p[at]!=q){
     char c=p[at++];if(c=='<')return e;
     if(c=='&'){size_t b=at;while(at<n&&p[at]!=';'&&at-b<24)at++;if(at>=n||p[at]!=';'||!entity(p+b,at-b,a.value))return e;at++;}
     else a.value+=c;
     if(a.value.size()>1024)return e;
    }
    if(at>=n)return e;at++;e.attrs.push_back(std::move(a));space();
   }
   return e;
  }
  e.kind=Event::Done;return e;
 }
};
struct Item{std::string id,path,media;};
struct Result{uint8_t* data=nullptr;uint32_t length=0;unsigned chapters=0;const char* error="EPUB invalid archive";};
struct Writer{
 Buffer& out;size_t used=0;bool pending=false;
 explicit Writer(Buffer& b):out(b){}
 bool add(const char* p,size_t n){if(n>TextMax-used)return false;memcpy(out.p+used,p,n);used+=n;return true;}
 bool br(unsigned count){pending=false;while(used&&out.p[used-1]==' ')used--;if(!used)return true;unsigned have=0;while(have<used&&out.p[used-1-have]=='\n')have++;while(have<count){if(!add("\n",1))return false;have++;}return true;}
 bool text(const char* p,size_t n,bool literal){
  for(size_t i=0;i<n;i++){
   char c=p[i];if(ws(c)){pending=used&&out.p[used-1]!='\n';continue;}
   std::string ent;const char* data=&c;size_t len=1;
   if(c=='&'&&!literal){size_t b=i+1,e=b;while(e<n&&p[e]!=';'&&e-b<24)e++;if(e==n||p[e]!=';'||!entity(p+b,e-b,ent))return false;i=e;if(ent==" "){pending=used&&out.p[used-1]!='\n';continue;}data=ent.data();len=ent.size();}
   if(pending){if(!add(" ",1))return false;pending=false;}if(!add(data,len))return false;
  }return true;
 }
};
static inline unsigned block(const std::string& n){return n=="p"||n=="div"||n=="section"||n=="article"||n=="blockquote"||n=="h1"||n=="h2"||n=="h3"||n=="h4"||n=="h5"||n=="h6"?2:n=="br"||n=="li"||n=="tr"||n=="hr"||n=="pre"?1:0;}
static inline bool chapter(const Buffer& b,Writer& w,const IO& io){
 XML xml(b);std::vector<std::string> stack;bool body=false,seen=false;unsigned ignored=0;uint32_t events=0;
 while(true){
  Event e=xml.next();if(e.kind==Event::Error)return false;if(e.kind==Event::Done)return seen&&stack.empty()&&!body;
  if(++events%64==0)io.yield();
  if(e.kind==Event::Text){if(body&&!ignored&&!w.text(e.text,e.len,e.cdata))return false;continue;}
  if(e.kind==Event::Start){
   if(e.name=="body"){if(body||seen||e.self)return false;body=seen=true;}
   if(body&&!ignored&&block(e.name)&&!w.br(block(e.name)))return false;
   if(!e.self){if(stack.size()>=64)return false;stack.push_back(e.name);if(body&&(e.name=="script"||e.name=="style"||e.name=="svg"||e.name=="math"||e.name=="audio"||e.name=="video"))ignored++;}
  }else{
   if(stack.empty()||stack.back()!=e.name)return false;
   if(body&&(e.name=="script"||e.name=="style"||e.name=="svg"||e.name=="math"||e.name=="audio"||e.name=="video")){if(!ignored)return false;ignored--;}
   if(body&&!ignored&&block(e.name)&&!w.br(block(e.name)))return false;
   if(e.name=="body"){if(!body||ignored)return false;body=false;}
   stack.pop_back();
  }
 }
}
static inline Result read(const IO& io,uint32_t size){
 Result r;Zip zip(io,size);if(!zip.open())return r;
 if(zip.has("META-INF/encryption.xml")){r.error="EPUB encrypted or DRM";return r;}
 Buffer xml(io);
 if(!zip.extract("mimetype",xml)||xml.n!=20||memcmp(xml.p,"application/epub+zip",20)){r.error="EPUB invalid mimetype";return r;}
 if(!zip.extract("META-INF/container.xml",xml)){r.error="EPUB missing container";return r;}
 std::string opf;
 {XML x(xml);while(true){auto e=x.next();if(e.kind==Event::Error){r.error="EPUB invalid container";return r;}if(e.kind==Event::Done)break;
  if(e.kind==Event::Start&&e.name=="rootfile"&&opf.empty())opf=e.get("full-path");}}
 if(!validName(opf)||!zip.extract(opf,xml)){r.error="EPUB invalid package";return r;}
 std::vector<Item> items;std::vector<std::string> spine;bool manifest=false,inSpine=false;
 {XML x(xml);while(true){auto e=x.next();if(e.kind==Event::Error){r.error="EPUB invalid package";return r;}if(e.kind==Event::Done)break;
  if(e.kind==Event::Start){
   if(e.name=="manifest"&&!e.self)manifest=true;
   else if(e.name=="spine"&&!e.self)inSpine=true;
   else if(manifest&&e.name=="item"){
    if(items.size()>=SpineMax){r.error="EPUB manifest limit";return r;}
    Item item;item.id=e.get("id");item.media=e.get("media-type");auto href=e.get("href");
    if(item.id.empty()||item.id.size()>128||item.media.size()>128){r.error="EPUB invalid manifest";return r;}
    for(const auto& i:items)if(i.id==item.id){r.error="EPUB duplicate item";return r;}
    if(item.media=="application/xhtml+xml"&&!resolve(opf,href,item.path)){r.error="EPUB invalid chapter path";return r;}
    items.push_back(std::move(item));
   }else if(inSpine&&e.name=="itemref"&&e.get("linear")!="no"){
    auto id=e.get("idref");if(id.empty()||id.size()>128||spine.size()>=SpineMax){r.error="EPUB spine limit";return r;}spine.push_back(std::move(id));
   }
  }else if(e.kind==Event::End){if(e.name=="manifest")manifest=false;if(e.name=="spine")inSpine=false;}
 }}
 if(spine.empty()){r.error="EPUB empty spine";return r;}
 Buffer text(io);if(!text.make(TextMax)){r.error="PSRAM unavailable";return r;}Writer writer{text};
 for(const auto& id:spine){
  const Item* item=nullptr;for(const auto& i:items)if(i.id==id){item=&i;break;}
  if(!item||item->media!="application/xhtml+xml"||item->path.empty()){r.error="EPUB unsupported spine item";return r;}
  if(!zip.extract(item->path,xml)){r.error="EPUB chapter read or CRC error";return r;}
  if(!writer.br(2)||!chapter(xml,writer,io)){r.error="EPUB XHTML or text limit";return r;}
  r.chapters++;io.yield();
 }
 while(writer.used&&ws(char(text.p[writer.used-1])))writer.used--;
 if(!writer.used){r.error="EPUB empty text";return r;}
 r.length=writer.used;r.data=text.take();r.error=nullptr;return r;
}
} // namespace mp_epub
