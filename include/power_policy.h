#pragma once
#include <stdint.h>
namespace mp_power {
struct Policy {
 bool wifi, bt, eco;
 Policy(bool w=true,bool b=false,bool e=false):wifi(e?false:w),bt(e?false:b),eco(e){}
 uint8_t encode()const{return (wifi?1:0)|(bt?2:0)|(eco?4:0);}
 static Policy decode(uint8_t v){
  if(v>4)return Policy(false,false,false);
  return Policy(v&1,v&2,v&4);
 }
 Policy radios(bool w,bool b)const{return Policy(w,b,eco&&!w&&!b);}
 Policy economy(bool enabled)const{return enabled?Policy(false,false,true):Policy(wifi,bt,false);}
 bool quietReader(bool reading,bool setup,bool rfIdle)const{return eco&&reading&&!setup&&rfIdle&&!wifi&&!bt;}
};
struct IdleClock {
 uint32_t lastBusy=0;
 void busy(uint32_t now){lastBusy=now;}
 bool low(uint32_t now,bool eligible)const{return eligible&&uint32_t(now-lastBusy)>=2000U;}
};
}
