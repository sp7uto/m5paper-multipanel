#pragma once
#include <stdio.h>
#include <string.h>
#include "power_history.h"
namespace mp_power_web {
inline int windowIndex(const char* s){
 if(!s||!*s||!strcmp(s,"24"))return 2;
 if(!strcmp(s,"1"))return 0;
 if(!strcmp(s,"6"))return 1;
 if(!strcmp(s,"168"))return 3;
 return -1;
}
inline uint64_t window(unsigned i){const uint64_t windows[]={3600000ULL,21600000ULL,86400000ULL,604800000ULL};return i<4?windows[i]:0;}
inline bool coordinates(const mp_power_history::Point& p,uint64_t now,uint64_t span,int& x,int& y){
 if(!span||p.ms>now||now-p.ms>span||!mp_power_stats::validVoltage(p.mv))return false;
 x=48+int((span-(now-p.ms))*600ULL/span);
 y=12+(4500-p.mv)*180/2000;
 return true;
}
inline int csvRow(char* out,size_t n,const mp_power_history::Point& p){
 char row[48];
 int count=mp_power_stats::validVoltage(p.mv)?snprintf(row,sizeof(row),"%llu,%d,OK\r\n",(unsigned long long)p.ms,int(p.mv)):snprintf(row,sizeof(row),"%llu,,INVALID\r\n",(unsigned long long)p.ms);
 if(!out||count<0||size_t(count)>=sizeof(row)||size_t(count)>=n)return -1;
 memcpy(out,row,size_t(count)+1);return count;
}
}
