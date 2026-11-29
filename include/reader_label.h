#pragma once
#include <stdint.h>
namespace mp_reader_label {
// Decode a bounded UTF-8 byte sequence without altering the book buffer.
static inline uint32_t decode(const uint8_t* data,uint32_t& at,uint32_t end){
 if(at>=end)return 0;
 uint8_t c=data[at++];if(c<128)return c;
 unsigned count;uint32_t cp,mincp;
 if(c>=0xc2&&c<=0xdf){count=1;cp=c&31;mincp=128;}
 else if(c>=0xe0&&c<=0xef){count=2;cp=c&15;mincp=2048;}
 else if(c>=0xf0&&c<=0xf4){count=3;cp=c&7;mincp=65536;}
 else return 0xfffd;
 if(count>end-at){at=end;return 0xfffd;}
 while(count--){uint8_t b=data[at];if((b&0xc0)!=0x80)return 0xfffd;at++;cp=(cp<<6)|(b&63);}
 if(cp<mincp||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return 0xfffd;
 return cp;
}
struct Fit {uint32_t end;bool ellipsis;};
// Preserve whole codepoints, measure real glyph widths and reserve ellipsis
// only when truncation is necessary. Width and draw use the same font.
template<class Width> static inline Fit fit(const uint8_t* data,uint32_t len,int maxWidth,Width width){
 if(maxWidth<=0)return {0,false};
 int used=0;uint32_t at=0;
 while(at<len){uint32_t cp=decode(data,at,len);int w=width(cp);if(w>maxWidth-used)break;used+=w;if(at==len)return {len,false};}
 if(!len)return {0,false};
 int dots=width(0x2026);if(dots>maxWidth)return {0,false};
 used=0;at=0;uint32_t end=0;
 while(at<len){uint32_t cp=decode(data,at,len);int w=width(cp);if(w>maxWidth-dots-used)break;used+=w;end=at;}
 return {end,true};
}
}
