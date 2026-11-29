#include "reader_ui.h"
#include <cassert>
#include <cstdio>
using namespace mp_reader_ui;
int main(){
 const int widths[]={540,960};
 for(int width:widths)for(int margin=8;margin<=64;margin+=8){
  assert(textWidth(width,margin,false)==width-2*margin);
  assert(textWidth(width,margin,true)>0);
  assert(margin+textWidth(width,margin,true)+MarkClearance<=markX(width));
  assert(width-(markX(width)+MarkWidth)==MarkInset);
  if(margin>=Gutter)assert(textWidth(width,margin,true)==width-2*margin);
 }
 assert(MarkTop>0&&MarkHeight==30&&MarkWidth==18);
 assert(NormalMarkTop>=72&&NormalMarkTop+NormalMarkHeight<=96);
 for(int width:widths){assert(NormalPathX+normalPathWidth(width)+MarkClearance<=markX(width));assert(normalPathWidth(width)>0);}
 assert(nativeAscii("GO TO")&&nativeAscii("NEXT MATCH")&&nativeAscii("a"));
 assert(!nativeAscii(u8"ą")&&!nativeAscii(u8"WRÓĆ")&&!nativeAscii("a\n"));
 puts("READER_FULLSCREEN_BOOKMARK_GEOMETRY_OK=1");
}
