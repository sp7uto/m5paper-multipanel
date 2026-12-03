#include "pocket_rehearsal.h"
#include <cassert>
#include <cstdio>
using namespace mp_pocket;
struct Sim{
 Rehearsal r;uint32_t t;TrialResult result=TrialResult::Pending;
 Sim(uint32_t start=0):t(start){r.begin(t);}
 void hold(bool p,unsigned ms){for(unsigned i=0;i<ms;++i)result=r.sample(++t,p);}
 void boot(){hold(false,100);hold(true,2200);hold(false,100);}
 void unlock(){hold(true,180);hold(false,100);hold(true,3100);hold(false,100);}
};
int main(){
 {Sim s;s.boot();s.unlock();assert(s.result==TrialResult::Accepted);}
 {Sim s;s.hold(true,26000);assert(s.result==TrialResult::Rejected);}
 {Sim s;s.hold(false,26000);assert(s.result==TrialResult::Rejected);}
 {Sim s;s.boot();s.hold(true,900);assert(s.result==TrialResult::Rejected);}
 {Sim s;s.boot();s.hold(false,11000);assert(s.result==TrialResult::Rejected);}
 {Sim s;s.boot();s.hold(true,180);s.hold(false,100);s.hold(true,2800);s.hold(false,100);assert(s.result==TrialResult::Rejected);}
 {Sim s(UINT32_MAX-1000);s.boot();s.unlock();assert(s.result==TrialResult::Accepted);}
 {Sim s;s.boot();s.hold(true,180);s.hold(false,100);s.hold(true,3100);assert(s.result==TrialResult::Pending);}
 puts("POCKET_REHEARSAL_TESTS=8/8 OK");
}
