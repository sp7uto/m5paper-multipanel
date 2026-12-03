#include "web_control.h"
#include <cassert>
#include <cstdio>
using namespace mp_web_control;
int main(){
 assert(parsePolicy(nullptr)==-1&&parsePolicy("")==-1&&parsePolicy("5")==-1&&parsePolicy("01")==-1&&parsePolicy("1x")==-1);
 for(int a=0;a<5;a++)for(int b=0;b<5;b++){
  assert(decide(a,b,(a+1)%5,true)==Decision::Stale);
  assert(decide(a,b,a,true)==(a==b?Decision::Unchanged:Decision::Apply));
  assert(decide(a,b,a,false)==(a==b?Decision::Unchanged:((a&1)&&!(b&1))?Decision::Confirm:Decision::Apply));
 }
 assert(decide(-1,0,1,true)==Decision::Invalid);
 puts("WEB_CONTROL_TESTS=OK");
}
