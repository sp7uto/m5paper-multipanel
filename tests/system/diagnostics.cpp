#include "system_diagnostics.h"
#include <cassert>
#include <cstdio>
using namespace mp_diag;
int main(){
 assert(radio(false,false,false)==State::Off);
 assert(radio(false,true,false)==State::Error);
 assert(radio(true,true,false)==State::Ready);
 assert(radio(true,false,false)==State::Error);
 assert(radio(true,false,false,true)==State::Waiting);
 assert(radio(true,true,true)==State::Error);
 assert(storage(false,false)==State::Off&&storage(true,true)==State::Ready&&storage(true,false)==State::Error);
 assert(service(false,false,false)==State::Off);
 assert(service(false,true,true)==State::Error);
 assert(service(true,false,false)==State::Error);
 assert(service(true,true,false)==State::Waiting);
 assert(service(true,true,true)==State::Ready);
 puts("SYSTEM_DIAGNOSTICS_TESTS=OK");
}
