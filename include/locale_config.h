#pragma once
#include <stddef.h>
#include <string.h>
namespace mp_locale {
constexpr unsigned Modules=10,LegacyModules=8;
constexpr unsigned Gallery=8,Reader=9;
static inline bool valid(const char* v,size_t n,unsigned modules){
 if(n!=modules+1||(v[0]!='e'&&v[0]!='p'))return false;
 for(unsigned i=1;i<n;i++)if(v[i]!='i'&&v[i]!='e'&&v[i]!='p')return false;
 return true;
}
static inline bool expand(const char* v,size_t n,char (&out)[Modules+2]){
 if(valid(v,n,Modules)){memcpy(out,v,n);out[n]=0;return true;}
 if(!valid(v,n,LegacyModules))return false;
 memcpy(out,v,n);for(unsigned i=n;i<=Modules;i++)out[i]='i';out[Modules+1]=0;return true;
}
static inline char effective(const char* v,unsigned i){return i>=Modules||v[i+1]=='i'?v[0]:v[i+1];}
}
