#pragma once
#include <Arduino.h>
#include <time.h>
#include "aprs.h"

// Display timezone only: Europe/Warsaw under current EU rules.
// Keep the process timezone UTC for historyEpoch() and APRS cache.
static int panelClockOffset(const struct tm& utc){
 const int month=utc.tm_mon+1;
 if(month<3||month>10)return 3600;
 if(month>3&&month<10)return 7200;
 // EU changeover is the last Sunday in March/October at 01:00 UTC.
 bool past=(utc.tm_mday-utc.tm_wday>=25)&&(utc.tm_wday!=0||utc.tm_hour>=1);
 return ((month==3&&past)||(month==10&&!past))?7200:3600;
}
static bool panelClockFormat(uint32_t epoch,char* out,size_t len,int* offset=nullptr){
 if(epoch<1700000000UL||epoch>2147476447UL)return false;
 time_t utc=time_t(epoch);struct tm parts={};
 if(!gmtime_r(&utc,&parts))return false;
 int seconds=panelClockOffset(parts);
 time_t local=time_t(epoch+uint32_t(seconds));
 if(!gmtime_r(&local,&parts))return false;
 if(strftime(out,len,"%Y-%m-%d %H:%M",&parts)!=16)return false;
 if(offset)*offset=seconds;
 return true;
}
static String panelClockLabel(){
 char label[17]={};
 if(!panelClockFormat(aprsUtc(),label,sizeof(label)))return "---------- --:--";
 return String(label);
}
static void panelClockDiagnostics(){
 uint32_t utc=aprsUtc();char label[17]={};int offset=0;
 bool valid=panelClockFormat(utc,label,sizeof(label),&offset);
 Serial.println(String("MP_CLOCK_SYNC=")+(valid?"1":"0"));
 Serial.println(String("MP_CLOCK_LOCAL=")+(valid?label:"---------- --:--"));
 Serial.println("MP_CLOCK_UTC="+String(utc));
 Serial.println("MP_CLOCK_OFFSET_SECONDS="+String(offset));
 Serial.println("MP_CLOCK_ZONE=Europe/Warsaw");
 Serial.println("MP_CLOCK_END=OK");
}
