#pragma once
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include <esp_sntp.h>
#include "aprs.h"

#include "generated_aprs_roots.h"

// Public map query only; never transmit. No credentials or insecure TLS fallback.
class HistoryBuffer : public Stream {
 public:
  String data;
  bool overflow=false;
  int available() override{return 0;}
  int read() override{return -1;}
  int peek() override{return -1;}
  void flush() override{}
  size_t write(uint8_t c) override{return write(&c,1);}
  size_t write(const uint8_t* bytes,size_t n) override{
   if(overflow||n>32768-data.length()){overflow=true;return 0;}
   if(!data.concat(reinterpret_cast<const char*>(bytes),n)){overflow=true;return 0;}
   return n;
  }
};
static int64_t historyEpoch(JsonVariantConst v){
 const char* t=v.as<const char*>();
 if(!t&&v.is<int64_t>()){int64_t n=v.as<int64_t>();return n>100000000000LL?n/1000:n;}
 if(!t||!*t)return 0;
 char* end=nullptr;long long n=strtoll(t,&end,10);
 if(end&&!*end)return n>100000000000LL?n/1000:n;
 struct tm tmv={};int Y,M,D,h,m,sec;char zone[16]={};
 if(sscanf(t,"%d-%d-%dT%d:%d:%d%15s",&Y,&M,&D,&h,&m,&sec,zone)!=7)return 0;
 size_t len=strlen(zone);if(!len||zone[len-1]!='Z'||Y<2020||Y>2100||M<1||M>12||D<1||D>31||h>23||m>59||sec>60)return 0;
 for(size_t i=0;i+1<len;i++)if(i==0?zone[i]!='.':!isdigit((unsigned char)zone[i]))return 0;
 tmv.tm_year=Y-1900;tmv.tm_mon=M-1;tmv.tm_mday=D;tmv.tm_hour=h;tmv.tm_min=m;tmv.tm_sec=sec;
 return mktime(&tmv); // configTime below sets UTC.
}
static bool historyRow(JsonObjectConst row,const String& exact){
 const char* call=row["callsign"]|"";
 if(!aprsValidCall(String(call))||(exact.length()&&exact!=call))return false;
 if(!row["latitude"].is<float>()||!row["longitude"].is<float>())return false;
 int64_t stamp=historyEpoch(row["lastHeardAt"]),now=time(nullptr);
 if(stamp<=0||stamp>now||now-stamp>1800){historyOldRows.fetch_add(1);return false;}
 AprsStation p;p.lat=row["latitude"].as<float>();p.lon=row["longitude"].as<float>();
 if(!aprsGeo(p))return false;
 strlcpy(p.call,call,sizeof(p.call));p.history=true;p.seen=millis();p.ageOffset=uint32_t(now-stamp)*1000;p.utc=uint32_t(stamp);
 // API classification, not guessed symbol from SSID. Unknown stays unknown.
 String type=row["stationType"]|"";type.toLowerCase();
 if(type=="mobile"||type=="vehicle"||type=="car")p.symbol='>';
 else if(type=="bike"||type=="bicycle")p.symbol='b';
 else if(type=="runner"||type=="person"||type=="pedestrian")p.symbol='[';
 else if(type=="truck")p.symbol='k';
 p.table='/';
 if(row["altitude"].is<float>())p.altitude=row["altitude"].as<float>();
 if(row["course"].is<float>())p.course=row["course"].as<float>();
 // Speed unit is not specified in the public Station schema; retain unknown until verified.
 aprsStore(p);return true;
}
static void historySetError(const String& error){
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);historyError=error.substring(0,240);xSemaphoreGive(aprsConfigLock);
}
static int historyFetch(uint32_t gen,float lat,float lon,float radius,String* watch){
 if(aprsPause.load()||gen!=aprsGeneration.load())return -5;
 historyAttempts.fetch_add(1);historyLastAt=millis();historyBytes=0;historyRows=0;historyOldRows=0;historyHttp=0;historyTransport=0;aprsHistoryCount=0;historySetError("");
 float dy=radius/110.5f,dx=radius/(110.5f*max(0.01f,cosf(lat*DEG_TO_RAD)));
 float north=min(90.0f,lat+dy),south=max(-90.0f,lat-dy),east=lon+dx,west=lon-dx;
 if(east>180||west< -180){east=180;west=-180;}
 String fields="{callsign stationType latitude longitude altitude course lastHeardAt}";
 String query="{local:stations(bounds:{north:"+String(north,6)+",south:"+String(south,6)+",east:"+String(east,6)+",west:"+String(west,6)+"},limit:40)"+fields;
 for(int i=0;i<3;i++)if(watch[i].length())query+=" w"+String(i)+":stations(bounds:{north:90,south:-90,east:180,west:-180},filters:{callsign:\""+watch[i]+"\"},limit:5)"+fields;
 query+="}";
 StaticJsonDocument<2048> request;request["query"]=query;String body;serializeJson(request,body);
 HistoryBuffer response;response.data.reserve(8192);
 IPAddress resolved;
 if(!WiFi.hostByName("openaprs.ai",resolved)){historySetError("DNS resolution failed");return -2;}
 if(aprsPause.load()||gen!=aprsGeneration.load())return -5;
 WiFiClientSecure tls;
 tls.setCACert(aprsRootsPem);
 tls.setHandshakeTimeout(12);
 HTTPClient http;
 if(!http.begin(tls,"https://openaprs.ai/api/graphql")){historySetError("HTTP client initialization failed");return -1;}
 http.setConnectTimeout(10000);http.setTimeout(12000);http.setReuse(false);
 http.addHeader("Content-Type","application/json");http.addHeader("Accept","application/json");
 if(aprsPause.load()||gen!=aprsGeneration.load()){http.end();return -5;}
 int status=http.POST(body);historyHttp=status>0?status:0;historyTransport=status<0?status:0;
 if(status<=0){
  char detail[160]={};int tlsError=tls.lastError(detail,sizeof(detail));
  historySetError(String("HTTP ")+HTTPClient::errorToString(status)+"; TLS "+String(tlsError)+" "+detail+"; DNS "+resolved.toString());
  http.end();return -2;
 }
 if(status!=200){historySetError("HTTP "+String(status));http.end();return status;}
 if(http.getSize()>32768){historySetError("Response exceeds limit");http.end();return -2;}
 int readResult=http.writeToStream(&response);http.end();
 historyBytes=response.data.length();
 if(readResult<0||response.overflow){historyTransport=readResult;historySetError(response.overflow?"Response exceeds limit":HTTPClient::errorToString(readResult));return -2;}
 DynamicJsonDocument doc(24576);auto jsonError=deserializeJson(doc,response.data);
 if(jsonError){historySetError(jsonError.c_str());return -3;}
 if(doc["errors"].is<JsonArrayConst>()){const char* message=doc["errors"][0]["message"]|"GraphQL error";historySetError(message);}
 if(!doc["data"]["local"].is<JsonArrayConst>()){if(!doc["errors"].is<JsonArrayConst>())historySetError("Missing data.local");return -4;}
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);
 if(gen!=aprsGeneration.load()||aprsPause.load()){xSemaphoreGive(aprsConfigLock);return -5;}
 uint32_t count=0;
 for(JsonObjectConst row:doc["data"]["local"].as<JsonArrayConst>()){historyRows.fetch_add(1);if(historyRow(row,""))count++;}
 for(int i=0;i<3;i++)if(watch[i].length())for(JsonObjectConst row:doc["data"]["w"+String(i)].as<JsonArrayConst>()){historyRows.fetch_add(1);if(historyRow(row,watch[i]))count++;}
 aprsHistoryCount=count;xSemaphoreGive(aprsConfigLock);return doc["errors"].is<JsonArrayConst>()?206:200;
}
static void aprsTimeSynced(struct timeval*){aprsClockSynced=true;}
static void aprsHistoryWorker(void*){
 uint32_t last=0,done=0;bool online=false,clockStarted=false;
 for(;;){
  bool connected=!aprsPause.load()&&WiFi.status()==WL_CONNECTED;
  if(!connected){if(clockStarted){sntp_stop();clockStarted=false;}online=false;vTaskDelay(pdMS_TO_TICKS(1000));continue;}
  if(!clockStarted){sntp_set_time_sync_notification_cb(aprsTimeSynced);configTime(0,0,"pool.ntp.org","time.cloudflare.com");clockStarted=true;}
  if(!aprsUtc()){aprsHistoryStatus=-6;vTaskDelay(pdMS_TO_TICKS(1000));continue;}
  uint32_t gen=aprsGeneration.load(),now=millis();
  if((!online||gen!=done||now-last>=300000UL)&&(!last||now-last>=15000UL)){
   float lat,lon,rad;String watch[3];bool enabled;
   xSemaphoreTake(aprsConfigLock,portMAX_DELAY);lat=aprsLat;lon=aprsLon;rad=aprsRadius;enabled=aprsValidCall(aprsCall);for(int i=0;i<3;i++)watch[i]=aprsWatch[i];gen=aprsGeneration.load();xSemaphoreGive(aprsConfigLock);
   online=true;done=gen;last=now;
   if(enabled&&!aprsPause.load()){aprsHistoryStatus=-8;int status=historyFetch(gen,lat,lon,rad,watch);aprsHistoryStatus=status;aprsRevision.fetch_add(1);}
  }
  vTaskDelay(pdMS_TO_TICKS(1000));
 }
}
