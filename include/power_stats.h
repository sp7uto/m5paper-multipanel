#pragma once
#include <stdint.h>
namespace mp_power_stats {
struct Sample {
 bool wifi,bt,reader,eco,trial;
};
struct Counters {
 uint64_t elapsed=0,observed=0,unknown=0,wifi=0,bt=0,rfOff=0,reader=0,eco=0,trial=0;
 uint32_t last=0;
 Sample previous{};
 bool initialized=false;
 void update(uint32_t now,Sample next){
  if(!initialized){last=now;previous=next;initialized=true;return;}
  uint32_t dt=now-last;last=now;elapsed+=dt;
  // Do not attribute long blocking intervals to an unobserved state.
  if(dt>5000){unknown+=dt;previous=next;return;}
  observed+=dt;
  if(previous.wifi)wifi+=dt;
  if(previous.bt)bt+=dt;
  if(!previous.wifi&&!previous.bt)rfOff+=dt;
  if(previous.reader)reader+=dt;
  if(previous.eco)eco+=dt;
  if(previous.trial)trial+=dt;
  previous=next;
 }
};
inline bool validVoltage(int mv){return mv>=2500&&mv<=4500;}
inline bool validLevel(int pct,int mv){return pct>=0&&pct<=100&&validVoltage(mv);}
}
