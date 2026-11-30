#pragma once
#include <Arduino.h>
#include <M5Unified.h>
#include <atomic>
#include <math.h>
#include "aprs_history.h"

// Current model data and next local calendar day; local SHT30 is independent.
struct MpWeather {
 bool valid=false, failed=false;
 uint32_t updated=0, generation=0;
 float lat=NAN, lon=NAN, temp=NAN, feels=NAN, humidity=NAN, pressure=NAN, wind=NAN, direction=NAN, rain=NAN, clouds=NAN;
 float low=NAN, high=NAN, probability=NAN, total=NAN, gust=NAN;
 int code=-1, tomorrowCode=-1;
 char stamp[17]={}, tomorrow[11]={}, sunrise[6]={}, sunset[6]={};
};
static MpWeather mpWeather;
static portMUX_TYPE mpWeatherMux=portMUX_INITIALIZER_UNLOCKED;
static std::atomic<bool> meteoActive(false),meteoRefresh(true);
static std::atomic<uint32_t> meteoRevision(0);
static MpWeather meteoSnapshot(){
 portENTER_CRITICAL(&mpWeatherMux);MpWeather s=mpWeather;portEXIT_CRITICAL(&mpWeatherMux);return s;
}
static void meteoPublish(const MpWeather& s){
 portENTER_CRITICAL(&mpWeatherMux);mpWeather=s;portEXIT_CRITICAL(&mpWeatherMux);meteoRevision.fetch_add(1);
}
static float meteoNumber(JsonVariantConst v){return v.is<float>()&&isfinite(v.as<float>())?v.as<float>():NAN;}
static bool meteoDate(const char* p){return p&&strlen(p)>=10&&p[4]=='-'&&p[7]=='-';}
static void meteoTime(char* out,const char* p){if(p&&strlen(p)>=16) {memcpy(out,p+11,5);out[5]=0;}}
static bool meteoFetch(float lat,float lon,MpWeather& s){
 String url="https://api.open-meteo.com/v1/forecast?latitude="+String(lat,6)+"&longitude="+String(lon,6)
  +"&current=temperature_2m,apparent_temperature,relative_humidity_2m,pressure_msl,wind_speed_10m,wind_direction_10m,precipitation,cloud_cover,weather_code"
  +"&daily=weather_code,temperature_2m_min,temperature_2m_max,precipitation_probability_max,precipitation_sum,wind_gusts_10m_max,sunrise,sunset&timezone=auto&forecast_days=2";
 Serial.printf("METEO_STAGE=HTTPS_BEGIN HEAP=%u INTERNAL=%u LARGEST=%u STACK=%u\n",ESP.getFreeHeap(),(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),(unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),(unsigned)uxTaskGetStackHighWaterMark(nullptr));
 WiFiClientSecure tls;tls.setCACert(weatherRootsPem);tls.setHandshakeTimeout(10);
 HTTPClient http;http.setConnectTimeout(6000);http.setTimeout(8000);http.setReuse(false);
 if(!http.begin(tls,url))return false;
 http.addHeader("Accept","application/json");
 Serial.println("METEO_STAGE=HTTP_GET");vTaskDelay(pdMS_TO_TICKS(20));
 int status=http.GET();Serial.printf("METEO_HTTP=%d\n",status);vTaskDelay(pdMS_TO_TICKS(20));
 if(status!=200||http.getSize()>8192){http.end();return false;}
 Serial.println("METEO_STAGE=BODY");
 HistoryBuffer response;int count=http.writeToStream(&response);http.end();vTaskDelay(pdMS_TO_TICKS(20));
 if(count<0||response.overflow||response.data.length()>8192)return false;
 DynamicJsonDocument doc(8192);
 if(deserializeJson(doc,response.data))return false;
 JsonObjectConst cur=doc["current"],daily=doc["daily"];
 const char* stamp=cur["time"]|"",*date0=daily["time"][0]|"",*date1=daily["time"][1]|"";
 if(!meteoDate(stamp)||strlen(stamp)<16||!meteoDate(date0)||!meteoDate(date1)||strncmp(stamp,date0,10)||strncmp(date0,date1,10)>=0)return false;
 MpWeather next;
 next.lat=lat;next.lon=lon;
 next.temp=meteoNumber(cur["temperature_2m"]);next.feels=meteoNumber(cur["apparent_temperature"]);
 next.humidity=meteoNumber(cur["relative_humidity_2m"]);next.pressure=meteoNumber(cur["pressure_msl"]);
 next.wind=meteoNumber(cur["wind_speed_10m"]);next.direction=meteoNumber(cur["wind_direction_10m"]);
 next.rain=meteoNumber(cur["precipitation"]);next.clouds=meteoNumber(cur["cloud_cover"]);next.code=cur["weather_code"]|-1;
 next.low=meteoNumber(daily["temperature_2m_min"][1]);next.high=meteoNumber(daily["temperature_2m_max"][1]);
 next.probability=meteoNumber(daily["precipitation_probability_max"][1]);next.total=meteoNumber(daily["precipitation_sum"][1]);
 next.gust=meteoNumber(daily["wind_gusts_10m_max"][1]);next.tomorrowCode=daily["weather_code"][1]|-1;
 if(!isfinite(next.temp)||!isfinite(next.low)||!isfinite(next.high)||next.low>next.high||next.code<0||next.tomorrowCode<0)return false;
 memcpy(next.stamp,stamp,16);memcpy(next.tomorrow,date1,10);
 meteoTime(next.sunrise,daily["sunrise"][1]|"");meteoTime(next.sunset,daily["sunset"][1]|"");
 next.valid=true;next.updated=millis();s=next;return true;
}
// Called exclusively by the existing APRS HTTPS worker, never concurrently with
// historyFetch. No second TLS task/stack. Yield CPU to idle at equal priority;
// watchdog remains enabled. Wi-Fi/reader/UI keep their existing priorities.
static void meteoService(){
 static uint32_t last=0,interval=0,genDone=UINT32_MAX;
 static bool wasActive=false;
 bool active=meteoActive.load()&&!aprsPause.load()&&WiFi.status()==WL_CONNECTED;
 if(active&&!wasActive)meteoRefresh=true;
 wasActive=active;
 if(!active||!aprsUtc()||!aprsConfigLock)return;
 uint32_t now=millis(),gen=aprsGeneration.load();
 if(!(meteoRefresh.load()||gen!=genDone||!interval||now-last>=interval)|| (last&&now-last<15000UL))return;
 last=now;
 if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<64000||
    heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<24000){
  Serial.println("METEO_DEFER_LOW_INTERNAL_HEAP");return;
 }
 meteoRefresh.exchange(false);
 float lat,lon;
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);lat=aprsLat;lon=aprsLon;gen=aprsGeneration.load();xSemaphoreGive(aprsConfigLock);
 MpWeather s=meteoSnapshot();
 if(s.generation!=gen)s=MpWeather();
 UBaseType_t priority=uxTaskPriorityGet(nullptr);
 vTaskPrioritySet(nullptr,tskIDLE_PRIORITY);
 vTaskDelay(pdMS_TO_TICKS(20));
 bool ok=meteoFetch(lat,lon,s);
 vTaskDelay(pdMS_TO_TICKS(20));
 vTaskPrioritySet(nullptr,priority);
 genDone=gen;interval=ok?900000UL:60000UL;
 if(gen==aprsGeneration.load()&&!aprsPause.load()){s.generation=gen;s.failed=!ok;meteoPublish(s);}
 Serial.printf("METEO_FETCH_OK=%d STACK=%u\n",ok,(unsigned)uxTaskGetStackHighWaterMark(nullptr));
}
// Read the onboard SHT30 using the already initialized internal I2C bus.
// Main loop only, no concurrent M5.update or display operations.
struct MpLocalSensor {bool valid=false;float temp=NAN,humidity=NAN;uint32_t updated=0;};
static MpLocalSensor meteoLocal;
static uint32_t meteoSensorAt=0;
static bool meteoSensorPending=false,meteoSensorRequested=true;
static uint8_t meteoCrc(const uint8_t* bytes){
 uint8_t crc=0xff;
 for(int i=0;i<2;i++){crc^=bytes[i];for(int j=0;j<8;j++)crc=(crc&0x80)?uint8_t((crc<<1)^0x31):uint8_t(crc<<1);}
 return crc;
}
static bool meteoLocalPoll(){
 uint32_t now=millis();
 if(meteoSensorPending){
  if(now-meteoSensorAt<20)return false;
  meteoSensorPending=false;uint8_t b[6]={};
  auto& bus=M5.In_I2C;
  bool ok=bus.start(0x44,true,100000);
  if(ok){ok=bus.read(b,sizeof(b),true);bool stopped=bus.stop();ok=ok&&stopped;}
  else bus.stop();
  ok=ok&&meteoCrc(b)==b[2]&&meteoCrc(b+3)==b[5];
  if(ok){
   uint16_t t=(uint16_t(b[0])<<8)|b[1],h=(uint16_t(b[3])<<8)|b[4];
   meteoLocal.temp=-45.0f+175.0f*t/65535.0f;meteoLocal.humidity=100.0f*h/65535.0f;meteoLocal.updated=now;
  }
  meteoLocal.valid=ok;Serial.printf("METEO_SHT30_OK=%d\n",ok);return true;
 }
 if(!meteoSensorRequested&&now-meteoSensorAt<60000UL)return false;
 meteoSensorRequested=false;meteoSensorAt=now;
 // High repeatability single shot, no clock stretching, heater remains off.
 bool ok=M5.In_I2C.writeRegister8(0x44,0x24,0x00,100000);
 if(ok){meteoSensorPending=true;return false;}
 meteoLocal.valid=false;Serial.println("METEO_SHT30_OK=0");return true;
}
