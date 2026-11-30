#pragma once
#include <stdint.h>
// Main-loop monotonic timer. A pending reset arms only after the page is drawn.
// No zero-deadline sentinel; unsigned elapsed arithmetic survives millis wrap.
namespace mp_reader_auto {
struct Timer {
 bool armed=false;
 uint32_t since=0;
 void reset(){armed=false;}
 bool sync(uint32_t now,bool eligible){
  if(!eligible){reset();return false;}
  if(armed)return false;
  since=now;armed=true;return true;
 }
 uint32_t remaining(uint32_t now,uint32_t interval)const{
  if(!armed)return interval;
  uint32_t elapsed=now-since;return elapsed>=interval?0:interval-elapsed;
 }
 bool due(uint32_t now,uint32_t interval)const{return armed&&remaining(now,interval)==0;}
};
inline bool eligible(bool enabled,bool ready,bool frame,bool settings,bool nav,uint32_t start,uint32_t end,uint32_t length){
 return enabled&&ready&&frame&&!settings&&!nav&&end>start&&end<length;
}
}
