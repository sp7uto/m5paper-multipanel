#pragma once
#include <stdint.h>
namespace mp_recovery {
// An already-held side key is the only candidate. No delay for normal boots.
class BootGesture {
 uint32_t started;
 bool candidate;
 public:
 BootGesture(uint32_t now,bool pressed):started(now),candidate(pressed){}
 bool sample(uint32_t now,bool pressed){
  if(!pressed)candidate=false;
  return candidate&&uint32_t(now-started)>=1200U;
 }
 bool pending()const{return candidate;}
};
// Require a fresh release, a deliberate hold, and a final release.
class ExitGesture {
 bool released=false,holding=false,accepted=false;
 uint32_t started=0;
 public:
 bool sample(uint32_t now,bool pressed){
  if(accepted)return true;
  if(!released){if(!pressed)released=true;return false;}
  if(pressed){if(!holding){holding=true;started=now;}return false;}
  if(holding){holding=false;if(uint32_t(now-started)>=2000U)accepted=true;}
  return accepted;
 }
};
}
