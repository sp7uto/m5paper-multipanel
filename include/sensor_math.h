#pragma once
#include <math.h>
#include <stdint.h>
namespace mp_sensor {
struct Corrections {float temp=0,humidity=0;};
inline bool valid(const Corrections& c){return isfinite(c.temp)&&isfinite(c.humidity)&&fabsf(c.temp)<=20&&fabsf(c.humidity)<=50;}
struct Values {float temp=NAN,humidity=NAN,dew=NAN,absolute=NAN,vpd=NAN,vapor=NAN;};
inline Values calculate(float t,float h,const Corrections& c){
 Values v;if(!isfinite(t)||!isfinite(h)||!valid(c))return v;
 v.temp=t+c.temp;v.humidity=fminf(100,fmaxf(0,h+c.humidity));
 // Magnus over liquid water; restrict derived values to supported ambient range.
 if(v.temp< -45||v.temp>60)return v;
 const float sat=6.112f*expf(17.62f*v.temp/(243.12f+v.temp));
 v.vapor=sat*v.humidity/100;v.vpd=(sat-v.vapor)/10;
 v.absolute=216.7f*v.vapor/(273.15f+v.temp);
 if(v.humidity>0){float g=logf(v.humidity/100)+17.62f*v.temp/(243.12f+v.temp);v.dew=243.12f*g/(17.62f-g);}
 return v;
}
struct Sample {uint32_t at=0;float temp=NAN,humidity=NAN;};
struct History {
 static const unsigned capacity=61;
 Sample data[capacity];unsigned next=0,count=0;
 void add(uint32_t at,float t,float h){
  if(!isfinite(t)||!isfinite(h)||h<0||h>100)return;
  if(count&&uint32_t(at-get(count-1).at)<60000UL)return;
  data[next].at=at;data[next].temp=t;data[next].humidity=h;next=(next+1)%capacity;if(count<capacity)count++;
 }
 const Sample& get(unsigned i)const{return data[(next+capacity-count+i)%capacity];}
};
struct Stats {unsigned count=0;float lo=NAN,hi=NAN,mean=NAN;};
inline Stats stats(const History& h,uint32_t now,const Corrections& c,bool humidity){
 Stats s;float total=0;
 for(unsigned i=0;i<h.count;i++){const auto& p=h.get(i);if(uint32_t(now-p.at)>3600000UL)continue;auto v=calculate(p.temp,p.humidity,c);float n=humidity?v.humidity:v.temp;if(!isfinite(n))continue;
 if(!s.count)s.lo=s.hi=n;else{s.lo=fminf(s.lo,n);s.hi=fmaxf(s.hi,n);}total+=n;s.count++;}
 if(s.count)s.mean=total/s.count;return s;
}
}
