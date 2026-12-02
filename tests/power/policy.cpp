#include "power_policy.h"
#include <cassert>
#include <cstdio>
using mp_power::Policy;
int main(){
 for(unsigned i=0;i<4;i++){auto p=Policy::decode(i);assert(p.encode()==i&&!p.eco);}
 auto e=Policy(true,true).economy(true);assert(e.eco&&!e.wifi&&!e.bt&&e.encode()==4);
 assert(Policy::decode(4).eco);
 for(unsigned i=5;i<=255;i++){auto p=Policy::decode(i);assert(!p.wifi&&!p.bt&&!p.eco);}
 auto off=e.economy(false);assert(!off.eco&&!off.wifi&&!off.bt);
 auto w=e.radios(true,false);assert(w.wifi&&!w.bt&&!w.eco);
 auto b=e.radios(false,true);assert(!b.wifi&&b.bt&&!b.eco);
 auto both=e.radios(true,true);assert(both.wifi&&both.bt&&!both.eco);
 assert(e.radios(false,false).eco);
 assert(e.quietReader(true,false,true));
 assert(!e.quietReader(false,false,true));
 assert(!e.quietReader(true,true,true));
 assert(!e.quietReader(true,false,false));
 assert(!off.quietReader(true,false,true));
 mp_power::IdleClock clock;
 clock.busy(100);
 assert(!clock.low(2099,true));
 assert(clock.low(2100,true));
 assert(!clock.low(2100,false));
 clock.busy(2100);
 assert(!clock.low(2101,true));
 clock.busy(UINT32_MAX-999);
 assert(!clock.low(999,true));
 assert(clock.low(1000,true));
 puts("POWER_POLICY_TESTS=OK");
}
