#include "power_stats.h"
#include <cassert>
#include <cstdio>
using namespace mp_power_stats;
int main(){
 Counters c;c.update(100,{true,false,false,false,false});
 c.update(1100,{false,true,false,false,false});
 c.update(2100,{false,false,true,true,false});
 c.update(3100,{false,false,false,false,true});
 c.update(4100,{false,false,false,false,false});
 assert(c.elapsed==4000&&c.observed==4000&&c.wifi==1000&&c.bt==1000&&c.rfOff==2000&&c.reader==1000&&c.eco==1000&&c.trial==1000);
 c.update(10101,{true,true,false,false,false});assert(c.unknown==6001&&c.elapsed==10001&&c.observed==4000);
 c.update(11101,{false,false,false,false,false});assert(c.wifi==2000&&c.bt==2000&&c.rfOff==2000);
 Counters wrap;wrap.update(UINT32_MAX-499,{false,false,true,true,false});wrap.update(500,{false,false,false,false,false});
 assert(wrap.elapsed==1000&&wrap.eco==1000);
 assert(validVoltage(2500)&&validVoltage(4500)&&!validVoltage(0)&&!validVoltage(2499)&&!validVoltage(4501));
 assert(validLevel(0,3300)&&validLevel(100,4200)&&!validLevel(-1,4000)&&!validLevel(101,4000)&&!validLevel(0,0));
 puts("POWER_STATS_TESTS=OK");
}
