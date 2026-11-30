#pragma once
#include <Arduino.h>
#include <M5Unified.h>
#include <math.h>
#include "sensor_math.h"

// Read the onboard SHT30 using the already initialized internal I2C bus.
// Main loop only, no concurrent M5.update or display operations.
struct MpLocalSensor {bool valid=false;float temp=NAN,humidity=NAN;uint32_t updated=0;};
static MpLocalSensor sensorLocal;
static mp_sensor::Corrections sensorCorrection;
static mp_sensor::History sensorHistory;
static uint32_t sensorAt=0;
static bool sensorPending=false,sensorRequested=true;
static uint8_t sensorCrc(const uint8_t* bytes){
 uint8_t crc=0xff;
 for(int i=0;i<2;i++){crc^=bytes[i];for(int j=0;j<8;j++)crc=(crc&0x80)?uint8_t((crc<<1)^0x31):uint8_t(crc<<1);}
 return crc;
}
static bool sensorLocalPoll(){
 uint32_t now=millis();
 if(sensorPending){
  if(now-sensorAt<20)return false;
  sensorPending=false;uint8_t b[6]={};
  auto& bus=M5.In_I2C;
  bool ok=bus.start(0x44,true,100000);
  if(ok){ok=bus.read(b,sizeof(b),true);bool stopped=bus.stop();ok=ok&&stopped;}
  else bus.stop();
  ok=ok&&sensorCrc(b)==b[2]&&sensorCrc(b+3)==b[5];
  if(ok){
   uint16_t t=(uint16_t(b[0])<<8)|b[1],h=(uint16_t(b[3])<<8)|b[4];
   sensorLocal.temp=-45.0f+175.0f*t/65535.0f;sensorLocal.humidity=100.0f*h/65535.0f;sensorLocal.updated=now;sensorHistory.add(now,sensorLocal.temp,sensorLocal.humidity);
  }
  sensorLocal.valid=ok;Serial.printf("SENSOR_SHT30_OK=%d\n",ok);return true;
 }
 if(!sensorRequested&&now-sensorAt<60000UL)return false;
 sensorRequested=false;sensorAt=now;
 // High repeatability single shot, no clock stretching, heater remains off.
 bool ok=M5.In_I2C.writeRegister8(0x44,0x24,0x00,100000);
 if(ok){sensorPending=true;return false;}
 sensorLocal.valid=false;Serial.println("SENSOR_SHT30_OK=0");return true;
}
