#pragma once
#include <stdint.h>
#include <stddef.h>
#include "power_stats.h"
namespace mp_power_history {
constexpr uint64_t Interval=900000ULL;
constexpr unsigned Capacity=673; // 7 days + endpoints at 15 min intervals
struct Point {uint64_t ms;int16_t mv;};
struct Summary {unsigned count=0;int16_t min=0,max=0,first=0,last=0;};
class History {
 Point data[Capacity]{};
 unsigned head=0,used=0;
 uint64_t attemptedAt=0;
 bool attempted=false;
 public:
 unsigned count()const{return used;}
 const Point& at(unsigned i)const{return data[(head+i)%Capacity];}
 bool due(uint64_t now)const{return !attempted||now-attemptedAt>=Interval;}
 bool record(uint64_t now,int mv){
  if(!due(now))return false;
  attempted=true;attemptedAt=now;
  // Invalid voltage is retained as a gap, never as zero-voltage measurement.
  Point p{now,int16_t(mp_power_stats::validVoltage(mv)?mv:-1)};
  if(used<Capacity){data[(head+used)%Capacity]=p;++used;}
  else{data[head]=p;head=(head+1)%Capacity;}
  return true;
 }
 Summary summarize(uint64_t now,uint64_t window)const{
  Summary s;
  for(unsigned i=0;i<used;i++){
   const auto& p=at(i);if(p.ms>now||now-p.ms>window||p.mv<0)continue;
   if(!s.count)s.min=s.max=s.first=p.mv;
   if(p.mv<s.min)s.min=p.mv;
   if(p.mv>s.max)s.max=p.mv;
   s.last=p.mv;++s.count;
  }
  return s;
 }
};
inline bool link(const Point& a,const Point& b){return a.mv>=0&&b.mv>=0&&b.ms>=a.ms&&b.ms-a.ms<=Interval+60000ULL;}
}
