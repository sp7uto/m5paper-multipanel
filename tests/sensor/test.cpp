#include "sensor_math.h"
#include <assert.h>
using namespace mp_sensor;
int main(){
 Corrections c;auto v=calculate(30,37.3f,c);
 assert(fabsf(v.dew-13.8f)<0.3f&&fabsf(v.absolute-11.3f)<0.2f&&fabsf(v.vpd-2.66f)<0.04f);
 c.temp=-8;c.humidity=13;v=calculate(30,37.3f,c);assert(fabsf(v.temp-22)<.01&&fabsf(v.humidity-50.3f)<.01);
 c.humidity=50;assert(calculate(20,80,c).humidity==100);
 c.humidity=-50;assert(calculate(20,20,c).humidity==0&&!isfinite(calculate(20,20,c).dew));
 c.temp=21;assert(!valid(c));assert(!isfinite(calculate(30,37,c).temp));
 c.temp=0;c.humidity=0;History h;h.add(0,20,40);h.add(1000,99,40);assert(h.count==1);h.add(60000,22,60);
 auto s=stats(h,60000,c,false);assert(s.count==2&&s.lo==20&&s.hi==22&&s.mean==21);
 assert(stats(h,3660001,c,false).count==0);
 History ring;for(unsigned i=0;i<70;i++)ring.add(i*60000,20,50);assert(ring.count==61&&ring.get(0).at==9*60000);
 History wrap;wrap.add(0xffff0000u,20,50);wrap.add(0xffff0000u+60000u,21,50);wrap.add(0xffff0000u+120000u,22,50);assert(stats(wrap,0xffff0000u+120000u,c,false).count==3);
}
