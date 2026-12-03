#include "power_history.h"
#include <cassert>
#include <cstdio>
using namespace mp_power_history;
int main(){
 History h;assert(h.due(0)&&h.record(0,4200));assert(!h.record(Interval-1,4100));
 assert(h.record(Interval,4100));assert(h.record(2*Interval,0));assert(h.record(4*Interval,3900));
 auto s=h.summarize(4*Interval,4*Interval);
 assert(s.count==3&&s.min==3900&&s.max==4200&&s.first==4200&&s.last==3900);
 assert(h.summarize(4*Interval,Interval).count==1);
 assert(link(h.at(0),h.at(1))&&!link(h.at(1),h.at(2))&&!link(h.at(2),h.at(3)));
 assert(!link(Point{0,4200},Point{2*Interval,4100}));
 assert(!h.summarize(10*Interval,Interval).count);
 History ring;
 for(unsigned i=0;i<Capacity+5;i++)assert(ring.record(uint64_t(i)*Interval,4000));
 assert(ring.count()==Capacity&&ring.at(0).ms==5*Interval&&ring.at(Capacity-1).ms==uint64_t(Capacity+4)*Interval);
 History big;assert(big.record(0xffffffffULL,4100));assert(big.record(0xffffffffULL+Interval,4000));
 assert(big.summarize(0xffffffffULL+Interval,Interval).count==2);
 puts("POWER_HISTORY_TESTS=OK");
}
