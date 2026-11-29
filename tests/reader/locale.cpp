#include "locale_config.h"
#include <cassert>
#include <cstdio>
using namespace mp_locale;
int main(){
 char config[Modules+2]="eiiiiiiiiii";
 assert(expand("peipiiiii",9,config));assert(!strcmp(config,"peipiiiiiii"));
 assert(effective(config,0)=='e'&&effective(config,2)=='p');
 assert(effective(config,Gallery)=='p'&&effective(config,Reader)=='p');
 assert(expand("piiiiiiiiep",11,config));assert(effective(config,Gallery)=='e'&&effective(config,Reader)=='p');
 assert(!expand("piiiiiiiiix",11,config));assert(!expand("pi",2,config));
 assert(effective(config,99)=='p');
 puts("LOCALE_MIGRATION_TESTS_OK=1");
}
