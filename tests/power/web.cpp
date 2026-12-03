#include "power_web.h"
#include <cassert>
#include <cstdio>
using namespace mp_power_web;
int main(){
 assert(windowIndex(nullptr)==2&&windowIndex("")==2&&windowIndex("24")==2);
 assert(windowIndex("1")==0&&windowIndex("6")==1&&windowIndex("168")==3);
 assert(windowIndex("7")==-1&&windowIndex("1<script>")==-1&&windowIndex("999999")==-1);
 assert(window(0)==3600000ULL&&window(3)==604800000ULL&&window(4)==0);
 int x=0,y=0;
 assert(coordinates({0,4500},3600000,3600000,x,y)&&x==48&&y==12);
 assert(coordinates({3600000,2500},3600000,3600000,x,y)&&x==648&&y==192);
 assert(!coordinates({0,-1},0,1,x,y)&&!coordinates({0,4000},2,1,x,y)&&!coordinates({2,4000},1,1,x,y)&&!coordinates({0,4000},0,0,x,y));
 char row[48];assert(csvRow(row,sizeof(row),{900000,4100})>0&&!strcmp(row,"900000,4100,OK\r\n"));
 assert(csvRow(row,sizeof(row),{UINT64_MAX,-1})>0&&!strcmp(row,"18446744073709551615,,INVALID\r\n"));
 assert(csvRow(row,4,{900000,4100})==-1);
 puts("POWER_WEB_TESTS=OK");
}
