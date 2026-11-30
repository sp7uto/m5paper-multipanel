#include "reader_auto.h"
#include <assert.h>
using namespace mp_reader_auto;
int main(){
 Timer t;assert(t.remaining(0,5000)==5000&&!t.due(0,5000));
 assert(t.sync(100,true)&&!t.sync(1000,true));assert(t.remaining(5099,5000)==1&&!t.due(5099,5000));assert(t.due(5100,5000));
 t.reset();assert(!t.due(10000,5000));assert(t.sync(12000,true));assert(!t.due(16999,5000)&&t.due(17000,5000));
 assert(!t.sync(17001,false)&&!t.armed);assert(!t.due(20000,5000));assert(t.sync(21000,true)&&!t.due(25999,5000));
 t.reset();assert(t.sync(0xfffffff0u,true));assert(!t.due(0xfffffff0u+4999u,5000)&&t.due(0xfffffff0u+5000u,5000));
 t.reset();assert(t.sync(0,true)&&t.due(5000,5000));
 assert(eligible(true,true,true,false,false,0,100,200));
 assert(!eligible(false,true,true,false,false,0,100,200));
 assert(!eligible(true,false,true,false,false,0,100,200));
 assert(!eligible(true,true,false,false,false,0,100,200));
 assert(!eligible(true,true,true,true,false,0,100,200));
 assert(!eligible(true,true,true,false,true,0,100,200));
 assert(!eligible(true,true,true,false,false,100,200,200));
 assert(!eligible(true,true,true,false,false,100,100,200));
 t.reset();assert(t.sync(100,true)&&!t.due(60099,60000)&&t.due(60100,60000));
 assert(!t.sync(60101,false)&&t.sync(70000,true));
}
