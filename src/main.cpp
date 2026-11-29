#include <M5Unified.h>
#include <math.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>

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
    String state=(i==0)?"READY":(i==2)?(connected?"ONLINE":"OFFLINE"):(i==7)?battery():"PLANNED";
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
void drawDetail(unsigned i){
  auto& d=M5.Display;
  glyph(i,28,90);
  textAt(tiles[i].title,92,97,4);
  textAt(tiles[i].subtitle,92,136,2);
  d.drawRoundRect(24,175,W-48,H-245,10,TFT_BLACK);
  if(i==0){
    infoRow(195,"Firmware","0.1.2 - UI preview");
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
  textAt(rotationSaved ? (rotation==3?"v0.1.2 | 180 deg":"v0.1.2 | 0 deg") : "Rotation not saved",W/2-125,H-34,2);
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
  if(rotation!=1 && rotation!=3)rotation=3;
  M5.Display.setRotation(rotation);
  WiFi.mode(WIFI_STA);
  if(ssid.length())WiFi.begin(ssid.c_str(),password.c_str());
  connected=WiFi.status()==WL_CONNECTED;
  server.on("/",HTTP_GET,[](){server.send(200,"text/plain","M5Paper MultiPanel - UI preview 0.1.2");});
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
    else if(!page){for(unsigned i=0;i<8;i++)if(tileRect(i).contains(t.x,t.y)){page=i+1;draw();break;}}
  }
  delay(30);
}
