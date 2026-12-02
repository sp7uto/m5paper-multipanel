#pragma once
#include <stdint.h>
namespace mp_pocket {
// Samples must be collected monotonically (millis() wrap is supported).
// Output is a decision only: the hardware adapter owns power and persistent lock.
enum class Result : uint8_t { Pending, Accepted, Rejected };
enum class Phase : uint8_t { InitialRelease, ShortDown, ShortUp, LongDown, LongUp };
class Unlock {
 static constexpr uint32_t debounce=35, shortMin=80, shortMax=600, longMin=3000, timeout=10000;
 uint32_t began, rawAt, downAt=0;
 bool raw, stable, known=false;
 Phase phase=Phase::InitialRelease;
 Result result=Result::Pending;
 public:
 Unlock(uint32_t now,bool pressed):began(now),rawAt(now),raw(pressed),stable(pressed){}
 Result sample(uint32_t now,bool pressed){
  if(result!=Result::Pending)return result;
  if(now-began>=timeout)return result=Result::Rejected;
  if(pressed!=raw){raw=pressed;rawAt=now;}
  if(known&&phase==Phase::ShortUp&&raw&&now-downAt>shortMax+debounce)return result=Result::Rejected;
  if(now-rawAt<debounce)return result;
  if(known&&raw==stable)return result;
  known=true;stable=raw;
  // Use start of debounced transition, not the polling time.
  uint32_t edge=rawAt;
  switch(phase){
   case Phase::InitialRelease:if(!stable)phase=Phase::ShortDown;break;
   case Phase::ShortDown:if(stable){downAt=edge;phase=Phase::ShortUp;}break;
   case Phase::ShortUp:if(!stable){uint32_t held=edge-downAt;if(held<shortMin||held>shortMax)return result=Result::Rejected;phase=Phase::LongDown;}break;
   case Phase::LongDown:if(stable){downAt=edge;phase=Phase::LongUp;}break;
   case Phase::LongUp:if(!stable)return result=(edge-downAt>=longMin?Result::Accepted:Result::Rejected);break;
  }
  return result;
 }
};
}
