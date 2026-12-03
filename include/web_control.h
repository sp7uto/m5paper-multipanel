#pragma once
#include <string.h>
#include "power_policy.h"
namespace mp_web_control {
inline int parsePolicy(const char* s){return s&&s[0]>='0'&&s[0]<='4'&&s[1]==0?s[0]-'0':-1;}
enum class Decision { Invalid, Stale, Confirm, Unchanged, Apply };
inline Decision decide(int expected,int desired,int actual,bool confirmed){
 if(expected<0||expected>4||desired<0||desired>4||actual<0||actual>4)return Decision::Invalid;
 if(expected!=actual)return Decision::Stale;
 if(desired==actual)return Decision::Unchanged;
 if((actual&1)&&!(desired&1)&&!confirmed)return Decision::Confirm;
 return Decision::Apply;
}
}
