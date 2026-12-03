#include "recovery_mode.h"
#include <cassert>
#include <cstdio>
using namespace mp_recovery;
int main(){
 {BootGesture b(0,false);assert(!b.pending()&&!b.sample(2000,true));}
 {BootGesture b(100,true);assert(!b.sample(1299,true)&&b.sample(1300,true));}
 {BootGesture b(0,true);assert(!b.sample(100,false)&&!b.pending()&&!b.sample(2000,true));}
 {BootGesture b(UINT32_MAX-599,true);assert(!b.sample(599,true)&&b.sample(600,true));}
 {ExitGesture e;assert(!e.sample(0,true)&&!e.sample(5000,true)&&!e.sample(5001,false));assert(!e.sample(5100,true)&&!e.sample(7099,false));assert(!e.sample(7200,true)&&e.sample(9200,false));}
 {ExitGesture e;assert(!e.sample(0,false)&&!e.sample(100,true)&&!e.sample(9000,true)&&e.sample(9001,false));}
 {ExitGesture e;assert(!e.sample(UINT32_MAX-1000,false)&&!e.sample(UINT32_MAX-999,true)&&e.sample(1000,false));}
 puts("RECOVERY_GESTURE_TESTS=7/7 OK");
}
