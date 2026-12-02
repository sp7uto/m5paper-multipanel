// Ported from sp7uto/pocket-terminal-LILYGO-T-Display-S3 include/aprs.h blob 72b1dd52d12f3fa737b6afd3549244b091e50224; adapted for M5Paper.
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <math.h>
#include <time.h>

static String aprsCall, aprsWatch[3];
static float aprsRadius=15, aprsLat=51.590748, aprsLon=18.736974;
static bool aprsAll=false;
static std::atomic<uint32_t> aprsRx(0),aprsPositions(0),aprsAccepted(0),aprsRejected(0),aprsRevision(0);
static std::atomic<bool> aprsRefresh(false),aprsOnline(false),aprsPause(false);
static std::atomic<bool> aprsClockSynced(false);
static uint32_t aprsUtc(){int64_t t=time(nullptr);return aprsClockSynced.load()&&t>=1700000000LL&&t<=2147483647LL?uint32_t(t):0;}
struct AprsStation {char call[16]={};float lat=0,lon=0,km=0,bearing=0,speed=NAN,course=NAN,altitude=NAN;uint32_t seen=0,ageOffset=0,utc=0;bool history=false,restored=false;char symbol=0,table=0;};
static AprsStation aprsStations[64];
static std::atomic<uint32_t> aprsGeneration(1),aprsHistoryCount(0);
static std::atomic<int> aprsHistoryStatus(0);
static std::atomic<uint32_t> historyAttempts(0),historyBytes(0),historyRows(0),historyOldRows(0),historyLastAt(0);
static std::atomic<int> historyHttp(0),historyTransport(0);
static String historyError;
static uint32_t aprsAge(const AprsStation& p){return millis()-p.seen+p.ageOffset;}
static bool aprsFresh(const AprsStation& p){
 if(!p.call[0]||aprsAge(p)>1800000UL)return false;
 if(p.restored){uint32_t now=aprsUtc();return now&&p.utc&&p.utc<=now&&now-p.utc<=1800;}
 return true;
}
static portMUX_TYPE aprsMux=portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t aprsConfigLock=nullptr;
static bool aprsValidCall(const String& s){
 if(s.length()<3||s.length()>15)return false;
 for(unsigned i=0;i<s.length();i++)if(!isalnum((unsigned char)s[i])&&s[i]!='-')return false;
 return true;
}
static bool aprsDigits(const String& s,int start,int count){
 for(int i=start;i<start+count;i++)if(i>=s.length()||!isdigit((unsigned char)s[i]))return false;
 return true;
}
static bool aprsBase91(const String& s,int pos,int count,uint32_t& v){
 v=0;for(int i=0;i<count;i++){int c=s[pos+i]-33;if(c<0||c>90)return false;v=v*91+c;}return true;
}
static bool aprsGeo(AprsStation& p){
 if(!isfinite(p.lat)||!isfinite(p.lon)||fabs(p.lat)>90||fabs(p.lon)>180)return false;
 double a=aprsLat*DEG_TO_RAD,b=p.lat*DEG_TO_RAD,dl=(p.lon-aprsLon)*DEG_TO_RAD,dp=b-a;
 double h=sin(dp/2)*sin(dp/2)+cos(a)*cos(b)*sin(dl/2)*sin(dl/2);
 p.km=6371*2*asin(sqrt(constrain(h,0.0,1.0)));
 p.bearing=fmod(atan2(sin(dl)*cos(b),cos(a)*sin(b)-sin(a)*cos(b)*cos(dl))*RAD_TO_DEG+360,360);
 return true;
}
static bool aprsDecode(const String& s,AprsStation& p){
 if(s.length()<2)return false;
 int pos=(s[0]=='!'||s[0]=='=')?1:(s[0]=='/'||s[0]=='@')?8:-1;
 if(pos<0||s.length()<pos+13)return false;
 if(aprsDigits(s,pos,4)&&s[pos+4]=='.'){
  if(s.length()<pos+19||!aprsDigits(s,pos+5,2)||!aprsDigits(s,pos+9,5)||s[pos+14]!='.'||!aprsDigits(s,pos+15,2))return false;
  char ns=s[pos+7],ew=s[pos+17];if((ns!='N'&&ns!='S')||(ew!='E'&&ew!='W'))return false;
  float lm=s.substring(pos+2,pos+7).toFloat(),om=s.substring(pos+12,pos+17).toFloat();if(lm>=60||om>=60)return false;
  p.lat=(s.substring(pos,pos+2).toInt()+lm/60)*(ns=='S'?-1:1);
  p.lon=(s.substring(pos+9,pos+12).toInt()+om/60)*(ew=='W'?-1:1);
  p.symbol=s[pos+18];p.table=s[pos+8];
  if(s.length()>=pos+26&&s[pos+22]=='/'&&aprsDigits(s,pos+19,3)&&aprsDigits(s,pos+23,3)){p.speed=s.substring(pos+23,pos+26).toInt()*1.852f;int c=s.substring(pos+19,pos+22).toInt();if(c>=1&&c<=360)p.course=c%360;}
 }else{
  uint32_t y,x;if(!aprsBase91(s,pos+1,4,y)||!aprsBase91(s,pos+5,4,x))return false;
  p.lat=90-y/380926.0;p.lon=-180+x/190463.0;p.symbol=s[pos+9];p.table=s[pos];
  int c=s[pos+10]-33,v=s[pos+11]-33;if(c>=0&&c<90&&v>=0&&v<=89){p.speed=(powf(1.08f,v)-1)*1.852f;p.course=c*4;}
 }
 int alt=s.indexOf("/A=",pos+13);if(alt>=0&&aprsDigits(s,alt+3,6))p.altitude=s.substring(alt+3,alt+9).toInt()*0.3048f;
 return aprsGeo(p);
}
static int aprsWatchIndex(const char* c){for(int i=0;i<3;i++)if(aprsWatch[i].length()&&aprsWatch[i]==c)return i;return -1;}
static bool aprsMobile(char c){return c=='>'||c=='b'||c=='['||c=='j'||c=='k'||c=='v'||c=='u'||c=='s'||c=='<'||c=='^'||c=='R';}
// All cache access is under aprsConfigLock; UI snapshots use the same mutex.
static bool aprsEligible(const AprsStation& p){return p.km<=aprsRadius&&(aprsAll||aprsMobile(p.symbol));}
static void aprsStore(AprsStation p){
 int slot=-1,empty=-1,oldest=-1;
 for(int i=0;i<64;i++){
  auto& q=aprsStations[i];
  if(q.call[0]&&!strcmp(q.call,p.call)){slot=i;break;}
  if(!aprsFresh(q)){if(empty<0)empty=i;}
  else if(aprsWatchIndex(q.call)<0&&(oldest<0||aprsAge(q)>aprsAge(aprsStations[oldest])))oldest=i;
 }
 if(slot>=0){
  auto& q=aprsStations[slot];
  if(p.restored&&aprsFresh(q)&&(!q.restored||aprsAge(q)<=aprsAge(p)))return;
  if(p.history&&!p.restored&&aprsFresh(q)&&((!q.history&&!q.restored)||aprsAge(q)<=aprsAge(p)))return;
 }else slot=empty>=0?empty:oldest;
 if(slot<0)return;
 aprsStations[slot]=p;aprsRevision.fetch_add(1);
}
static void aprsPacket(const String& packet){
 aprsRx.fetch_add(1);
 String frame=packet;
 for(int n=0;n<2;n++){int c=frame.indexOf(':');if(c>=0&&frame[c+1]=='}')frame=frame.substring(c+2);else break;}
 int gt=frame.indexOf('>'),colon=frame.indexOf(':');if(gt<=0||colon<=gt||gt>15)return;
 String call=frame.substring(0,gt);if(!aprsValidCall(call))return;
 AprsStation p;if(!aprsDecode(frame.substring(colon+1),p))return;
 aprsPositions.fetch_add(1);
 call.toCharArray(p.call,sizeof(p.call));p.seen=millis();p.utc=aprsUtc();
 if(aprsWatchIndex(p.call)>=0||aprsEligible(p))aprsAccepted.fetch_add(1);else aprsRejected.fetch_add(1);
 aprsStore(p);
}
struct AprsCounters {uint32_t rx=0,pos=0,ok=0,fil=0;};
static AprsCounters aprsCounters(){
 AprsCounters c;if(!aprsConfigLock)return c;
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);c.rx=aprsRx.load();c.pos=aprsPositions.load();c.ok=aprsAccepted.load();c.fil=aprsRejected.load();xSemaphoreGive(aprsConfigLock);return c;
}
static void aprsSnapshot(AprsStation* out){
 if(!aprsConfigLock)return;
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);
 for(int i=0;i<24;i++)out[i]=AprsStation();
 int n=3;
 for(auto p:aprsStations){
  if(!aprsFresh(p)||!aprsGeo(p))continue;
  int w=aprsWatchIndex(p.call);
  if(w>=0){out[w]=p;continue;}
  if(!aprsEligible(p))continue;
  if(n<24)out[n++]=p;
  else {int far=3;for(int j=4;j<24;j++)if(out[j].km>out[far].km)far=j;if(p.km<out[far].km)out[far]=p;}
 }
 xSemaphoreGive(aprsConfigLock);
}
static void aprsWorker(void*){
 WiFiClient client;String buffer;buffer.reserve(512);bool overflow=false;uint32_t last=0;
 for(;;){
  xSemaphoreTake(aprsConfigLock,portMAX_DELAY);bool callValid=aprsValidCall(aprsCall);xSemaphoreGive(aprsConfigLock);
  if(aprsPause.load()||WiFi.status()!=WL_CONNECTED||!callValid){client.stop();aprsOnline=false;vTaskDelay(pdMS_TO_TICKS(1000));continue;}
  if(aprsRefresh.exchange(false)){client.stop();aprsOnline=false;last=0;}
  if(!client.connected()){
   aprsOnline=false;if(last&&millis()-last<15000){vTaskDelay(pdMS_TO_TICKS(500));continue;}last=millis();
   if(client.connect("euro.aprs2.net",14580,4000)){
    if(aprsPause.load()){client.stop();aprsOnline=false;continue;}
    xSemaphoreTake(aprsConfigLock,portMAX_DELAY);
    String login="user "+aprsCall+" pass -1 vers MultiPanel 0.5.3.4 filter r/"+String(aprsLat,6)+"/"+String(aprsLon,6)+"/"+String(aprsRadius,0);
    String buddies;for(int i=0;i<3;i++)if(aprsWatch[i].length())buddies+="/"+aprsWatch[i];
    if(buddies.length())login+=" b"+buddies;
    xSemaphoreGive(aprsConfigLock);
    client.print(login+"\r\n");buffer="";overflow=false;
   }
  }
  int budget=2048;
  while(!aprsPause.load()&&client.available()&&budget--){
   char c=client.read();if(c=='\n'){
    if(!overflow){if(buffer.startsWith("#")&&buffer.indexOf("logresp")>=0)aprsOnline=buffer.indexOf("unverified")>=0||buffer.indexOf("verified")>=0;else if(!buffer.startsWith("#")){xSemaphoreTake(aprsConfigLock,portMAX_DELAY);if(!aprsPause.load()&&!aprsRefresh.load())aprsPacket(buffer);xSemaphoreGive(aprsConfigLock);}}
    buffer="";overflow=false;
   }else if(c!='\r'){if(buffer.length()<512&&!overflow)buffer+=c;else overflow=true;}
  }
  vTaskDelay(pdMS_TO_TICKS(50));
 }
}
