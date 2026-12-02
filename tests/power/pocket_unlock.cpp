#include "pocket_unlock.h"
#include <cassert>
#include <cstdio>
using namespace mp_pocket;
struct Sim {
 uint32_t now; bool pressed; Unlock u; Result r=Result::Pending;
 Sim(bool p=true,uint32_t start=0):now(start),pressed(p),u(now,p){}
 void wait(uint32_t ms){for(uint32_t i=0;i<ms;++i)r=u.sample(++now,pressed);}
 void set(bool p,uint32_t ms){pressed=p;wait(ms);}
 void prefix(){set(false,100);set(true,180);set(false,100);}
 void valid(){prefix();set(true,3100);set(false,100);}
};
int main(){
 {Sim s;s.valid();assert(s.r==Result::Accepted);}
 {Sim s(false);s.wait(100);s.valid();assert(s.r==Result::Accepted);}
 {Sim s;s.wait(12000);assert(s.r==Result::Rejected);}
 {Sim s;s.set(false,11000);assert(s.r==Result::Rejected);}
 {Sim s;s.set(false,100);s.set(true,700);assert(s.r==Result::Rejected);}
 {Sim s;s.set(false,100);s.set(true,50);s.set(false,100);assert(s.r==Result::Rejected);}
 {Sim s;s.prefix();s.set(true,2900);s.set(false,100);assert(s.r==Result::Rejected);}
 {Sim s;s.prefix();s.set(true,3100);assert(s.r==Result::Pending);s.wait(10000);assert(s.r==Result::Rejected);}
 {Sim s;s.set(false,100);s.set(true,10);s.set(false,10);s.set(true,180);s.set(false,100);s.set(true,3100);s.set(false,100);assert(s.r==Result::Accepted);}
 {Sim s(true,UINT32_MAX-200);s.valid();assert(s.r==Result::Accepted);}
 {Sim s;s.prefix();s.set(true,3000);s.set(false,100);assert(s.r==Result::Accepted);}
 {Sim s;s.valid();s.wait(11000);assert(s.r==Result::Accepted);}
 puts("POCKET_UNLOCK_TESTS=12/12 OK");
}
