#pragma once
#include "pocket_unlock.h"
namespace mp_pocket {
enum class TrialResult:uint8_t { Pending, Accepted, Rejected };
class Rehearsal {
 uint32_t started=0,heldAt=0;
 bool released=false,holding=false,confirm=false;
 Unlock unlock{0,false};
 TrialResult result=TrialResult::Pending;
 public:
 void begin(uint32_t now){started=now;heldAt=now;released=holding=confirm=false;result=TrialResult::Pending;}
 TrialResult sample(uint32_t now,bool pressed){
  if(result!=TrialResult::Pending)return result;
  // No real power-off: always return to UI if the trial cannot finish.
  if(now-started>=25000U)return result=TrialResult::Rejected;
  if(confirm){
   auto r=unlock.sample(now,pressed);
   if(r==Result::Accepted)return result=TrialResult::Accepted;
   if(r==Result::Rejected)return result=TrialResult::Rejected;
   return result;
  }
  if(!released){if(!pressed)released=true;return result;}
  if(!pressed){holding=false;return result;}
  if(!holding){holding=true;heldAt=now;}
  if(now-heldAt>=2000U){confirm=true;unlock=Unlock(now,true);}
  return result;
 }
};
}
