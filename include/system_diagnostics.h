#pragma once
#include <stdint.h>
namespace mp_diag {
enum class State:uint8_t { Off, Ready, Waiting, Error };
inline State radio(bool allowed,bool active,bool fault,bool onDemand=false){
 if(fault||(!allowed&&active))return State::Error;
 if(!allowed)return State::Off;
 if(active)return State::Ready;
 return onDemand?State::Waiting:State::Error;
}
inline State storage(bool mounted,bool verified){
 return !mounted?State::Off:verified?State::Ready:State::Error;
}
inline State service(bool enabled,bool running,bool online){
 if(!enabled)return running&&online?State::Error:State::Off;
 if(!running)return State::Error;
 return online?State::Ready:State::Waiting;
}
inline const char* name(State s){
 switch(s){case State::Off:return "OFF";case State::Ready:return "READY";case State::Waiting:return "WAIT";default:return "ERROR";}
}
}
