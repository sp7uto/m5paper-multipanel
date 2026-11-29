#include <M5Unified.h>
#include <math.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include "aprs.h"

Preferences prefs;
WebServer server(80);
String ssid, password;
bool connected = false;
bool serverStarted = false;
unsigned page = 0;
uint8_t rotation = 3;
bool rotationSaved = true;
int W, H;
struct Tile { const char* title; const char* subtitle; };
const Tile tiles[] = {
  {"SYSTEM","Device status"}, {"METEO","Weather"}, {"NETWORK","Connectivity"},
  {"APRS","Station monitor"}, {"SENSOR","Local sensors"}, {"HA","Home Assistant"},
  {"RADIO","Amateur radio"}, {"POWER","Battery"}
};
struct Rect { int x,y,w,h; bool contains(int px,int py) const {return px>=x && py>=y && px<x+w && py<y+h;} };
Rect tileRect(unsigned i) {
  const int gap=12, left=20, top=92, bottom=H-54;
  int w=(W-2*left-3*gap)/4, h=(bottom-top-gap)/2;
  return {left+int(i%4)*(w+gap),top+int(i/4)*(h+gap),w,h};
}
Rect homeRect(){return {20,H-46,160,36};}
Rect rotateRect(){return {W/2+130,H-46,145,36};}
Rect refreshRect(){return {W-180,H-46,160,36};}
void textAt(const String& s,int x,int y,int size,uint16_t color=TFT_BLACK,uint16_t bg=TFT_WHITE){
  auto& d=M5.Display;
  d.setTextColor(color,bg); d.setTextSize(size); d.setCursor(x,y); d.print(s);
}
void button(Rect r,const char* label){
  auto& d=M5.Display;
  d.fillRoundRect(r.x,r.y,r.w,r.h,7,TFT_BLACK);
  textAt(label,r.x+15,r.y+10,2,TFT_WHITE,TFT_BLACK);
}
void glyph(unsigned i,int x,int y){
  auto& d=M5.Display;
  switch(i){
    case 0: d.drawRoundRect(x+4,y+8,38,30,3,TFT_BLACK); d.drawRect(x+11,y+14,24,17,TFT_BLACK); d.drawFastHLine(x+13,y+43,20,TFT_BLACK); break;
    case 1: d.drawCircle(x+23,y+23,12,TFT_BLACK); for(int k=0;k<8;k++){float a=k*0.785398f;d.drawLine(x+23+int(16*cosf(a)),y+23+int(16*sinf(a)),x+23+int(21*cosf(a)),y+23+int(21*sinf(a)),TFT_BLACK);}break;
    case 2: d.drawCircle(x+23,y+22,19,TFT_BLACK);d.drawLine(x+4,y+22,x+42,y+22,TFT_BLACK);d.drawEllipse(x+23,y+22,9,19,TFT_BLACK); break;
    case 3: d.drawCircle(x+23,y+23,20,TFT_BLACK);d.drawCircle(x+23,y+23,10,TFT_BLACK);d.fillCircle(x+29,y+15,4,TFT_BLACK);d.drawLine(x+23,y+23,x+39,y+7,TFT_BLACK);break;
    case 4: d.drawRoundRect(x+16,y+3,12,29,5,TFT_BLACK);d.drawCircle(x+22,y+34,8,TFT_BLACK);d.fillCircle(x+22,y+34,4,TFT_BLACK);d.drawFastVLine(x+22,y+12,22,TFT_BLACK);break;
    case 5: d.drawTriangle(x+3,y+20,x+23,y+3,x+43,y+20,TFT_BLACK);d.drawRect(x+9,y+20,28,23,TFT_BLACK);d.drawRect(x+20,y+29,9,14,TFT_BLACK);break;
    case 6: d.drawLine(x+23,y+8,x+23,y+39,TFT_BLACK);d.drawLine(x+23,y+39,x+9,y+44,TFT_BLACK);d.drawLine(x+23,y+39,x+37,y+44,TFT_BLACK);d.drawLine(x+12,y+8,x+23,y+20,TFT_BLACK);d.drawLine(x+34,y+8,x+23,y+20,TFT_BLACK);break;
    case 7: d.drawRoundRect(x+3,y+12,36,23,3,TFT_BLACK);d.fillRect(x+39,y+18,5,11,TFT_BLACK);d.fillRect(x+8,y+17,19,13,TFT_BLACK);break;
  }
}
String battery(){
  int b=M5.Power.getBatteryLevel();
  return b>=0 && b<=100 ? String(b)+"%" : "N/A";
}
void drawHeader(){
  auto& d=M5.Display;
  d.fillRect(0,0,W,72,TFT_BLACK);
  textAt("MULTIPANEL",20,15,4,TFT_WHITE,TFT_BLACK);
  textAt("M5Paper | SP7UTO",22,49,2,TFT_WHITE,TFT_BLACK);
  textAt(connected?"Wi-Fi: ONLINE":"Wi-Fi: OFFLINE",W-280,14,2,TFT_WHITE,TFT_BLACK);
  textAt("BAT "+battery(),W-280,42,2,TFT_WHITE,TFT_BLACK);
}
void drawHome(){
  auto& d=M5.Display;
  for(unsigned i=0;i<8;i++){
    Rect r=tileRect(i);
    d.drawRoundRect(r.x,r.y,r.w,r.h,10,TFT_BLACK);
    d.drawRoundRect(r.x+1,r.y+1,r.w-2,r.h-2,9,TFT_BLACK);
    glyph(i,r.x+14,r.y+12);
    textAt(tiles[i].title,r.x+14,r.y+66,3);
    textAt(tiles[i].subtitle,r.x+14,r.y+97,2);
    String state=(i==0)?"READY":(i==2)?(connected?"ONLINE":"OFFLINE"):(i==7)?battery():(i==3)?(aprsOnline.load()?"LIVE":"OFFLINE"):"PLANNED";
    d.drawFastHLine(r.x+14,r.y+r.h-33,r.w-28,TFT_BLACK);
    textAt(state,r.x+14,r.y+r.h-25,2);
  }
}
void infoRow(int y,const char* label,const String& value){
  auto& d=M5.Display;
  textAt(label,44,y,2);
  textAt(value,310,y,3);
  d.drawFastHLine(44,y+34,W-88,TFT_BLACK);
}

static uint8_t radarMode=0;
static char selectedCall[16]={};
static uint32_t radarDrawAt=0;
static AprsStation displayed[24];
static int shownSlots[24],shownCount=0, listStart=0;
static Rect radarTab(int i){return {24+150*i,82,140,34};}
static Rect radarNext(){return {790,82,145,34};}
static bool fresh(const AprsStation& p){return p.seen&&millis()-p.seen<=1800000UL;}
static String metric(float v,const char* unit,int digits=0){return isfinite(v)?String(v,digits)+unit:"--";}
static const char* stationKind(const AprsStation& p){
 if(p.table!='/')return "OTHER";
 switch(p.symbol){case '>':return "CAR";case 'b':return "BIKE";case '[':return "RUN";case 'j':return "JOG";case 'k':return "TRUCK";case 'v':return "VAN";default:return "OTHER";}
}
static void stationIcon(const AprsStation& p,int x,int y){
 auto& d=M5.Display;
 if(p.table=='/'&&p.symbol=='>'){d.drawRoundRect(x-9,y-5,18,10,2,TFT_BLACK);d.drawLine(x-5,y-5,x-2,y-10,TFT_BLACK);d.drawLine(x-2,y-10,x+4,y-10,TFT_BLACK);d.drawLine(x+4,y-10,x+7,y-5,TFT_BLACK);d.fillCircle(x-5,y+6,2,TFT_BLACK);d.fillCircle(x+5,y+6,2,TFT_BLACK);}
 else if(p.table=='/'&&p.symbol=='b'){d.drawCircle(x-6,y+4,4,TFT_BLACK);d.drawCircle(x+6,y+4,4,TFT_BLACK);d.drawLine(x-6,y+4,x,y-4,TFT_BLACK);d.drawLine(x,y-4,x+6,y+4,TFT_BLACK);d.drawLine(x-6,y+4,x+6,y+4,TFT_BLACK);}
 else if(p.table=='/'&&(p.symbol=='['||p.symbol=='j')){d.fillCircle(x,y-8,2,TFT_BLACK);d.drawLine(x,y-5,x-2,y+1,TFT_BLACK);d.drawLine(x-2,y+1,x-7,y+7,TFT_BLACK);d.drawLine(x-2,y+1,x+5,y+7,TFT_BLACK);d.drawLine(x,y-5,x+6,y-1,TFT_BLACK);}
 else d.fillCircle(x,y,4,TFT_BLACK);
}
static void radarScreen(){
 auto& d=M5.Display;radarDrawAt=millis();aprsSnapshot(displayed);
 shownCount=0;
 for(int i=3;i<24;i++)if(fresh(displayed[i]))shownSlots[shownCount++]=i;
 // Include watched stations inside the local radius, without duplicating calls.
 for(int i=0;i<3;i++)if(fresh(displayed[i])&&displayed[i].km<=aprsRadius&& (aprsAll||aprsMobile(displayed[i].symbol)))shownSlots[shownCount++]=i;
 for(int i=0;i<shownCount;i++)for(int j=i+1;j<shownCount;j++)if(displayed[shownSlots[j]].km<displayed[shownSlots[i]].km){int v=shownSlots[i];shownSlots[i]=shownSlots[j];shownSlots[j]=v;}
 if(listStart>=shownCount)listStart=0;
 const char* tabs[]={"RADAR","TRACKERS","STATIONS"};
 for(int i=0;i<3;i++){Rect r=radarTab(i);if(radarMode==i)button(r,tabs[i]);else{d.drawRoundRect(r.x,r.y,r.w,r.h,6,TFT_BLACK);textAt(tabs[i],r.x+10,r.y+9,2);}}
 textAt(aprsOnline.load()?"APRS-IS LIVE":"APRS OFFLINE",490,90,2);
 if(radarMode==2)button(radarNext(),"NEXT");
 if(!ssid.length()){textAt("Configure Wi-Fi in SYSTEM > SETUP",35,125,2);}
 else if(!aprsCall.length()){textAt("Set APRS login in SYSTEM > SETUP",35,125,2);}
 else textAt(String(aprsRadius,0)+" km | "+String(shownCount)+" local | age <= 30 min",35,125,2);
 if(radarMode==0){
   const int cx=238,cy=317,rr=146;
   for(int r=rr/3;r<=rr;r+=rr/3)d.drawCircle(cx,cy,r,TFT_BLACK);
   d.drawFastHLine(cx-rr,cy,2*rr,TFT_BLACK);d.drawFastVLine(cx,cy-rr,2*rr,TFT_BLACK);
   textAt("N",cx-5,153,2);textAt("S",cx-5,469,2);textAt("W",cx-rr-19,cy-7,2);textAt("E",cx+rr+8,cy-7,2);
   d.fillCircle(cx,cy,4,TFT_BLACK);
   for(int j=0;j<shownCount;j++){const auto& p=displayed[shownSlots[j]];float a=p.bearing*DEG_TO_RAD, r=rr*min(1.0f,p.km/aprsRadius);stationIcon(p,cx+int(r*sinf(a)),cy-int(r*cosf(a)));}
   textAt("NEAREST STATIONS",435,158,3);
   if(!shownCount)textAt(aprsOnline.load()?"No fresh mobile stations":"Awaiting connection",435,205,2);
   for(int j=0;j<min(shownCount,6);j++){auto& p=displayed[shownSlots[j]];int y=199+j*43;stationIcon(p,447,y+10);textAt(p.call,470,y,2);textAt(metric(p.km," km",1),670,y,2);textAt(metric(p.bearing," deg"),800,y,2);d.drawFastHLine(435,y+29,495,TFT_BLACK);}
 }else if(radarMode==1){
   for(int i=0;i<3;i++){int y=161+i*100;auto& p=displayed[i];d.drawRoundRect(26,y,908,88,8,TFT_BLACK);textAt(aprsWatch[i].length()?aprsWatch[i]:"Not set",48,y+12,3);
     if(fresh(p)){stationIcon(p,355,y+24);textAt(stationKind(p),380,y+15,2);textAt(metric(p.km," km",1)+" / "+metric(p.bearing," deg"),550,y+15,2);textAt("Speed "+metric(p.speed," km/h",1)+"  Age "+String((millis()-p.seen)/60000)+" min",48,y+49,2);}
     else textAt("Waiting for fresh position",48,y+49,2);
   }
 }else if(radarMode==2){
   if(!shownCount)textAt("No fresh local stations",35,180,3);
   for(int j=0;j<6&&listStart+j<shownCount;j++){auto& p=displayed[shownSlots[listStart+j]];int y=161+j*52;stationIcon(p,45,y+14);textAt(p.call,72,y+5,3);textAt(stationKind(p),310,y+10,2);textAt(metric(p.km," km",1),480,y+10,2);textAt(metric(p.bearing," deg"),630,y+10,2);textAt(metric(p.speed," km/h",1),770,y+10,2);d.drawFastHLine(24,y+43,910,TFT_BLACK);}
 }else{
   AprsStation* p=nullptr;for(auto& q:displayed)if(fresh(q)&&!strcmp(q.call,selectedCall)){p=&q;break;}
   if(!p){textAt("Position expired / no fresh data",35,180,3);}
   else {textAt(p->call,35,162,4);textAt(stationKind(*p),390,174,2);infoRow(220,"Distance / bearing",metric(p->km," km",1)+" / "+metric(p->bearing," deg"));infoRow(275,"Speed / course",metric(p->speed," km/h",1)+" / "+metric(p->course," deg"));infoRow(330,"Altitude / age",metric(p->altitude," m")+" / "+String((millis()-p->seen)/60000)+" min");infoRow(385,"Position",String(p->lat,5)+", "+String(p->lon,5));}
 }
}
static bool radarTouch(int x,int y){
 for(int i=0;i<3;i++)if(radarTab(i).contains(x,y)){radarMode=i;listStart=0;return true;}
 if(radarMode==2&&radarNext().contains(x,y)){listStart+=6;if(listStart>=shownCount)listStart=0;return true;}
 int slot=-1;
 if(radarMode==0&&x>=435&&y>=199&&y<199+6*43){int j=(y-199)/43;if(j<shownCount)slot=shownSlots[j];}
 if(radarMode==1&&y>=161&&y<461){int j=(y-161)/100;if(fresh(displayed[j]))slot=j;}
 if(radarMode==2&&y>=161&&y<161+6*52){int j=listStart+(y-161)/52;if(j<shownCount)slot=shownSlots[j];}
 if(slot>=0){strlcpy(selectedCall,displayed[slot].call,sizeof(selectedCall));radarMode=3;return true;}
 return false;
}

void drawDetail(unsigned i){
  if(i==3){radarScreen();return;}
  auto& d=M5.Display;
  glyph(i,28,90);
  textAt(tiles[i].title,92,97,4);
  textAt(tiles[i].subtitle,92,136,2);
  d.drawRoundRect(24,175,W-48,H-245,10,TFT_BLACK);
  if(i==0){
    infoRow(195,"Firmware","0.1.3 - UI preview");
    infoRow(250,"Device","M5Paper v1.1");
    infoRow(305,"Uptime",String(millis()/1000)+" s");
    infoRow(360,"Free heap",String(ESP.getFreeHeap()/1024)+" KiB");
  }else if(i==2){
    infoRow(195,"Wi-Fi",connected?"Connected":"Offline");
    infoRow(250,"IPv4",connected?WiFi.localIP().toString():"N/A");
    infoRow(305,"RSSI",connected?String(WiFi.RSSI())+" dBm":"N/A");
    infoRow(360,"SSID",connected?WiFi.SSID():"Not connected");
  }else if(i==7){
    int level=M5.Power.getBatteryLevel();
    infoRow(195,"Battery level",battery());
    d.drawRoundRect(50,265,W-120,46,6,TFT_BLACK);
    if(level>=0&&level<=100)d.fillRect(55,270,(W-130)*level/100,36,TFT_BLACK);
    textAt("Refresh for current reading",50,340,2);
  }else{
    textAt("MODULE IN DEVELOPMENT",44,205,3);
    textAt("No live data available yet.",44,265,2);
    textAt("Use HOME to return to dashboard.",44,305,2);
  }
}
void draw(){
  auto& d=M5.Display;
  W=d.width(); H=d.height();
  d.startWrite();
  d.fillScreen(TFT_WHITE);
  drawHeader();
  if(page==0)drawHome();else drawDetail(page-1);
  d.drawFastHLine(20,H-50,W-40,TFT_BLACK);
  if(page)button(homeRect(),"HOME");
  else textAt("Tap a module",20,H-34,2);
  button(rotateRect(),"ROTATE");
  button(refreshRect(),"REFRESH");
  textAt(rotationSaved ? (rotation==3?"v0.1.3 | 180 deg":"v0.1.3 | 0 deg") : "Rotation not saved",W/2-125,H-34,2);
  d.endWrite();
}
void rotatePanel(){
  rotation = rotation == 3 ? 1 : 3;
  M5.Display.setRotation(rotation);
  rotationSaved = false;
  if(prefs.begin("multipanel",false)){
    rotationSaved = prefs.putUChar("rotation",rotation)==1;
    prefs.end();
  }
  page=0;
  draw();
  Serial.printf("ROTATION=%u SAVED=%d\n",rotation,rotationSaved);
}
void setup(){
  Serial.begin(115200);
  auto cfg=M5.config();
  M5.begin(cfg);
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  if(prefs.begin("multipanel",true)){
    ssid=prefs.getString("ssid",""); password=prefs.getString("password","");
    rotation=prefs.getUChar("rotation",3);
    prefs.end();
  }
  if(prefs.begin("multipanel",true)){
    aprsCall=prefs.getString("ac","SP7UTO");
    aprsRadius=constrain(prefs.getUInt("ar",15),1U,100U);
    aprsAll=prefs.getBool("aa",false);
    aprsLat=prefs.getFloat("lat",51.590748f);aprsLon=prefs.getFloat("lon",18.736974f);
    const char* defaults[]={"SP7UTO-4","SP7UTO-7","SP7UTO-9"};
    for(int i=0;i<3;i++)aprsWatch[i]=prefs.getString(("aw"+String(i)).c_str(),defaults[i]);
    prefs.end();
  }else{aprsCall="SP7UTO";aprsWatch[0]="SP7UTO-4";aprsWatch[1]="SP7UTO-7";aprsWatch[2]="SP7UTO-9";}
  if(rotation!=1 && rotation!=3)rotation=3;
  M5.Display.setRotation(rotation);
  WiFi.mode(WIFI_STA);
  if(ssid.length())WiFi.begin(ssid.c_str(),password.c_str());
  connected=WiFi.status()==WL_CONNECTED;
  server.on("/",HTTP_GET,[](){server.send(200,"text/plain","M5Paper MultiPanel - UI preview 0.1.3");});
  xTaskCreate(aprsWorker,"aprs",12288,nullptr,1,nullptr);
  draw();
  Serial.printf("MULTIPANEL_UI_READY width=%d height=%d\n",W,H);
}
void loop(){
  M5.update();
  bool now=WiFi.status()==WL_CONNECTED;
  if(now!=connected){connected=now;draw();}
  if(connected){if(!serverStarted){server.begin();serverStarted=true;}server.handleClient();}
  auto t=M5.Touch.getDetail();
  if(t.wasPressed()){
    if(rotateRect().contains(t.x,t.y))rotatePanel();
    else if(refreshRect().contains(t.x,t.y))draw();
    else if(page&&homeRect().contains(t.x,t.y)){page=0;draw();}
    else if(page==4&&radarTouch(t.x,t.y))draw();
    else if(!page){for(unsigned i=0;i<8;i++)if(tileRect(i).contains(t.x,t.y)){page=i+1;draw();break;}}
  }
  if(page==4&&millis()-radarDrawAt>=300000UL)draw();
  delay(30);
}
