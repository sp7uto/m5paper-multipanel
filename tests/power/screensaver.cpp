#include "pocket_screensaver.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
using namespace mp_screensaver;
int main(){
 unsigned checks=0;
 for(auto mode:{PanelMode::Last,PanelMode::Custom,PanelMode::Builtin}){
  for(int c=0;c<2;++c)for(int u=0;u<2;++u){
   assert(choose(Origin::Reader,mode,c,u)==(c?Image::Cover:Image::Last));++checks;
   Image expected=mode==PanelMode::Builtin?Image::Builtin:mode==PanelMode::Custom&&u?Image::Custom:Image::Last;
   assert(choose(Origin::Panel,mode,c,u)==expected);++checks;
  }
 }
 for(int a=0;a<2;++a)for(int b=0;b<2;++b)for(int c=0;c<2;++c){assert(mayPowerOff(a,b,c)==bool(a&&b&&c));++checks;}
 printf("SCREENSAVER_POLICY_TESTS=%u/%u OK\n",checks,checks);
}
