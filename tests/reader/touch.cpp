#include "reader_touch.h"
#include <cassert>
#include <cstdio>
using mp_reader_touch::Action;
using mp_reader_touch::zone;
int main(){
 for(int portrait=0;portrait<2;portrait++){
  int w=portrait?540:960,h=portrait?960:540,v=h-216;
  for(int full=0;full<2;full++){
   int y=full?h/2:96+v/2;
   assert(zone(0,y,w,h,full,v)==Action::Previous);
   assert(zone(w/4-1,y,w,h,full,v)==Action::Previous);
   assert(zone(w/4,y,w,h,full,v)==(full?Action::Controls:Action::None));
   assert(zone(w-w/4-1,y,w,h,full,v)==(full?Action::Controls:Action::None));
   assert(zone(w-w/4,y,w,h,full,v)==Action::Next);
   assert(zone(w-1,y,w,h,full,v)==Action::Next);
   assert(zone(-1,y,w,h,full,v)==Action::None);
   assert(zone(w,y,w,h,full,v)==Action::None);
   assert(zone(0,-1,w,h,full,v)==Action::None);
   assert(zone(w-1,h,w,h,full,v)==Action::None);
  }
  assert(zone(0,95,w,h,false,v)==Action::None);
  assert(zone(0,96,w,h,false,v)==Action::Previous);
  assert(zone(w-1,95+v,w,h,false,v)==Action::Next);
  assert(zone(w-1,96+v,w,h,false,v)==Action::None);
  assert(zone(w-1,h-46,w,h,false,v)==Action::None);
 }
 assert(zone(0,0,0,540,true,540)==Action::None);
 puts("READER_TOUCH_ZONE_TESTS_OK=1");
}
