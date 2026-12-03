#include <M5Unified.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <stdlib.h>
#include <mbedtls/sha256.h>
#include "aprs.h"
#include "aprs_history.h"
#include "sensors.h"
#include "panel_clock.h"
#include "storage.h"
#include "aprs_cache.h"
#include "multipanel_locale.h"
#include "reader_fonts_generated.h"
#include <esp32/rom/miniz.h>
#include "reader_epub.h"
#include "reader_touch.h"
#include "reader_label.h"
#include "reader_ui.h"
#include "reader_tools.h"
#include "bluetooth_manager.h"
#include "reader_auto.h"
#include "power_policy.h"
#include "power_stats.h"
#include "power_history.h"
#include "power_web.h"
#include "web_control.h"
#include "pocket_screensaver.h"
#include "pocket_resume.h"
#include "pocket_rehearsal.h"
#include "recovery_mode.h"
#include "system_diagnostics.h"
#include <esp32-hal-cpu.h>
// Experimental clock changes are disabled in normal builds until device validation.
#ifndef MP_EXPERIMENTAL_ECO_CPU
#define MP_EXPERIMENTAL_ECO_CPU 0
#endif
static constexpr bool ecoCpuExperiment=MP_EXPERIMENTAL_ECO_CPU==1;

Preferences prefs;
WebServer server(80);
String ssid, password;
bool connected = false;
bool serverStarted = false;
static bool wifiAllowed=true,btAllowed=false,readerEco=false;
static bool radioSettingsError=false,wifiApplyError=false;
static mp_power::IdleClock ecoClock;
static uint32_t normalCpuMHz=0;
static bool ecoCpuLow=false,ecoCpuFault=false;
static uint32_t ecoCpuTransitions=0,ecoCpuLowSince=0;
static uint64_t ecoCpuLowTotalMs=0;
static void ecoCpuBusy(){
 ecoClock.busy(millis());
 if(!ecoCpuLow)return;
 if(setCpuFrequencyMhz(normalCpuMHz)&&getCpuFrequencyMhz()==normalCpuMHz){ecoCpuLowTotalMs+=uint32_t(millis()-ecoCpuLowSince);ecoCpuLow=false;ecoCpuTransitions++;}
 else {ecoCpuFault=true;ecoCpuLow=getCpuFrequencyMhz()!=normalCpuMHz;Serial.println("MP_ECO_CPU_RESTORE_ERROR");}
}
static void ecoCpuIdle(bool eligible){
 if(!ecoCpuExperiment)return;
 if(!eligible){if(ecoCpuLow)ecoCpuBusy();return;}
 if(ecoCpuFault||ecoCpuLow||normalCpuMHz<=80||!ecoClock.low(millis(),eligible))return;
 if(setCpuFrequencyMhz(80)&&getCpuFrequencyMhz()==80){ecoCpuLowSince=millis();ecoCpuLow=true;ecoCpuTransitions++;}
 else {ecoCpuFault=true;ecoCpuLow=getCpuFrequencyMhz()!=normalCpuMHz;ecoCpuBusy();Serial.println("MP_ECO_CPU_LOW_ERROR");}
}
static bool radioSettingsSave(const mp_power::Policy& policy){
 if(!prefs.begin("multipanel",false))return false;
 const uint8_t value=policy.encode();
 bool ok=prefs.putUChar("radio_v1",value)==1&&prefs.getUChar("radio_v1",255)==value;
 prefs.end();return ok;
}
unsigned page = 0;
uint8_t rotation = 3;
bool rotationSaved = true;
int W, H;

static bool setupActive=false, setupAP=false;
static bool prepareSetupPassword();
static uint32_t setupStarted=0, rebootAt=0;
static String apName,apPassword,setupNonce;
static void newSetupNonce(){char buf[17];snprintf(buf,sizeof(buf),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());setupNonce=buf;}
static bool setupAuthorized(){
 if(setupAP&&setupActive)return true;
 if(WiFi.status()!=WL_CONNECTED||apPassword.length()!=8){server.send(503,"text/plain",webTr("Setup unavailable","Ustawienia niedostępne"));return false;}
 if(server.authenticate("admin",apPassword.c_str()))return true;
 server.requestAuthentication(DIGEST_AUTH,"MultiPanel","Authentication required");return false;
}
static int focus=-1;
static bool cleanField(const String& s){for(unsigned i=0;i<s.length();i++)if((unsigned char)s[i]<32||s[i]==127)return false;return true;}
static String esc(const String& s){String out;for(unsigned i=0;i<s.length();i++){switch(s[i]){case '&':out+="&amp;";break;case '<':out+="&lt;";break;case '>':out+="&gt;";break;case '"':out+="&quot;";break;case 39:out+="&#39;";break;default:out+=s[i];}}return out;}
static bool parseNumber(const String& s,float& v){if(!s.length())return false;char* end=nullptr;v=strtof(s.c_str(),&end);return end&&*end==0&&isfinite(v);}

static bool loadSetupRecord(const String& record){
 String fields[10];int start=0;
 for(int i=0;i<10;i++){int end=record.indexOf('\n',start);if(i==9){if(end>=0)return false;fields[i]=record.substring(start);}else{if(end<0)return false;fields[i]=record.substring(start,end);start=end+1;}}
 float lat,lon,rad;if(!parseNumber(fields[3],lat)||!parseNumber(fields[4],lon)||!parseNumber(fields[5],rad)||fabs(lat)>90||fabs(lon)>180||rad<1||rad>100||floorf(rad)!=rad)return false;
 if(!fields[0].length()||fields[0].length()>32||fields[1].length()<8||fields[1].length()>63|| (fields[2].length()&&!aprsValidCall(fields[2])))return false;
 for(int i=7;i<10;i++)if(fields[i].length()&&!aprsValidCall(fields[i]))return false;
 ssid=fields[0];password=fields[1];aprsCall=fields[2];aprsLat=lat;aprsLon=lon;aprsRadius=rad;aprsAll=fields[6]=="1";for(int i=0;i<3;i++)aprsWatch[i]=fields[i+7];return true;
}
static String langSelect(const String& name,char value,bool inherit){
 String h="<select name='"+name+"'>";
 if(inherit)h+="<option value=i"+String(value=='i'?" selected":"")+">"+webTr("Global (inherit)","Globalny (dziedzicz)")+"</option>";
 h+="<option value=p"+String(value=='p'?" selected":"")+">Polski</option><option value=e"+String(value=='e'?" selected":"")+">English</option></select>";
 return h;
}
static bool localeRedraw=false;
static void saveLocale(){
 if(!setupAuthorized())return;
 if(rebootAt||server.arg("nonce")!=setupNonce){server.send(403,"text/plain","Forbidden");return;}
 String record=server.arg("lg");for(unsigned i=0;i<mp_locale::Modules;i++)record+=server.arg("lm"+String(i));
 if(server.arg("lg").length()!=1){server.send(400,"text/plain","Invalid language");return;}
 for(unsigned i=0;i<mp_locale::Modules;i++)if(server.arg("lm"+String(i)).length()!=1){server.send(400,"text/plain","Invalid module language");return;}
 if(!localeValid(record)){server.send(400,"text/plain","Invalid language");return;}
 if(!prefs.begin("multipanel",false)){server.send(500,"text/plain","NVS unavailable");return;}
 bool ok=prefs.putString("lang_v2",record)==record.length()&&prefs.getString("lang_v2","")==record;prefs.end();
 if(!ok){server.send(500,"text/plain","NVS verification failed");return;}
 record.toCharArray(localeConfig,sizeof(localeConfig));localeRedraw=true;
 server.sendHeader("Location","/");server.send(303,"text/plain","");
}
static void aprsDiagnostics(){
 if(!setupAuthorized())return;
 AprsCounters c=aprsCounters();
 String detail;unsigned freshCount=0,localCount=0,watchedCount=0;
 if(aprsConfigLock){xSemaphoreTake(aprsConfigLock,portMAX_DELAY);detail=historyError;for(auto p:aprsStations)if(aprsFresh(p)&&aprsGeo(p)){freshCount++;if(aprsEligible(p))localCount++;if(aprsWatchIndex(p.call)>=0)watchedCount++;}xSemaphoreGive(aprsConfigLock);}
 String h="<!doctype html><html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>"+String(webTr("APRS diagnostics","Diagnostyka APRS"))+"</title><style>body{font:16px system-ui;max-width:740px;margin:24px auto;padding:12px}pre{white-space:pre-wrap;overflow-wrap:anywhere}</style><h1>"+String(webTr("APRS diagnostics","Diagnostyka APRS"))+"</h1><p><a href='/'>"+String(webTr("SETUP","USTAWIENIA"))+"</a> | <a href='/aprs'>"+String(webTr("Refresh","Odśwież"))+"</a></p><pre>";
 h+="APRS-IS="+String(aprsOnline.load()?"ONLINE":"OFFLINE")+"\nRX="+String(c.rx)+"\nPOS="+String(c.pos)+"\nOK="+String(c.ok)+"\nFIL="+String(c.fil)+"\nCACHE_FRESH="+String(freshCount)+"\nLOCAL="+String(localCount)+"\nWATCHED="+String(watchedCount);
 h+="\n\nAPI_STATUS="+String(aprsHistoryStatus.load())+"\nAPI_HTTP="+String(historyHttp.load())+"\nAPI_TRANSPORT="+String(historyTransport.load())+"\nAPI_ATTEMPTS="+String(historyAttempts.load())+"\nAPI_BYTES="+String(historyBytes.load())+"\nAPI_ROWS="+String(historyRows.load())+"\nAPI_AGE_REJECTED="+String(historyOldRows.load())+"\nAPI_POSITIONS="+String(aprsHistoryCount.load())+"\nAPI_ERROR="+esc(detail)+"\nUTC_EPOCH="+String((unsigned long)time(nullptr))+"\nFREE_HEAP="+String(ESP.getFreeHeap());
 h+="\nRADIUS_KM="+String(aprsRadius,0)+"\nALL_TYPES="+String(aprsAll?1:0)+"\n\n"+esc(cacheDiagnostics())+"</pre></html>";
 server.sendHeader("Cache-Control","no-store");server.send(200,"text/html; charset=utf-8",h);
}
static void storageDiagnostics(){
 if(!setupAuthorized())return;
 String h="<!doctype html><html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>"+String(webTr("MultiPanel STORAGE","MultiPanel PAMIĘĆ"))+"</title><h1>"+String(webTr("STORAGE","PAMIĘĆ"))+"</h1><p><a href='/'>"+String(webTr("SETUP","USTAWIENIA"))+"</a> | <a href='/files'>"+String(webTr("SD card","Karta SD"))+"</a></p><pre>";
 h+="SD_MOUNTED="+String(storageMounted?1:0)+"\nSD_TYPE="+storageType+"\nSD_CARD_MIB="+storageMiB(storageCardBytes)+"\nSD_TOTAL_MIB="+storageMiB(storageTotalBytes)+"\nSD_USED_MIB="+storageMiB(storageUsedBytes)+"\nSD_FREE_MIB="+storageMiB(storageFree())+"\nSD_TEST_OK="+String(storageVerified?1:0)+"\nSD_STATUS="+storageStatus+"\nSD_TEST_FILE=/multipanel/storage-test.txt</pre><p>Capacity refreshed after file operations / Pojemność aktualizowana po operacjach. No automatic formatting.</p>";
 h+="<form method=post action='/sd-lifecycle'><input type=hidden name=nonce value='"+esc(setupNonce)+"'><button name=action value='"+(storageMounted?String("unmount"):String("mount"))+"'>"+(storageMounted?webTr("Unmount SD","Odmontuj SD"):webTr("Mount SD","Zamontuj SD"))+"</button></form><p>"+webTr("Temporary upload candidates are marked in the file browser. Remove one only after inspecting it.","Pozostałości transferów oznaczono w przeglądarce plików. Usuń wybrany plik dopiero po sprawdzeniu.")+"</p></html>";
 server.sendHeader("Cache-Control","no-store");server.send(200,"text/html; charset=utf-8",h);
}
// SD-only file manager. All calls run on the main task; no SD access
// from APRS tasks. Reject ambiguous FAT path segments and escape HTML/URLs.
static bool sdPathValid(const String& p){
 if(!p.length()||p.length()>240||p[0]!='/')return false;
 if(p=="/")return true;
 if(p.endsWith("/"))return false;
 int start=1;
 for(unsigned i=1;i<=p.length();i++){
  if(i==p.length()||p[i]=='/'){
   String part=p.substring(start,i);
   if(!part.length()||part=="."||part==".."||part.endsWith(".")||part.endsWith(" "))return false;
   start=i+1;
  }else{unsigned char c=p[i];if(c<32||c==127||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;}
 }
 return true;
}
static String sdUrl(const String& p){
 const char* hex="0123456789ABCDEF";String out;
 for(unsigned i=0;i<p.length();i++){
  unsigned char c=p[i];
  if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.')out+=char(c);
  else{out+='%';out+=hex[c>>4];out+=hex[c&15];}
 }
 return out;
}
// Single-request SD uploads on the same task as display and SD browsing.
// Never publish a partial upload or overwrite an existing destination.
static constexpr uint32_t sdTransferMax=16UL*1024*1024;
static constexpr uint32_t sdReserve=64UL*1024;
static File sdUploadFile;
static String sdUploadTemp,sdUploadTarget,sdUploadDir,sdUploadName,sdUploadNonce;
static uint32_t sdUploadExpected=0,sdUploadWritten=0;
static bool sdUploadSeen=false,sdUploadComplete=false;
static int sdUploadCode=400;
static String sdUploadMessage;
static bool sdAuthorizedNoReply(){
 if(setupAP&&setupActive)return true;
 return WiFi.status()==WL_CONNECTED&&apPassword.length()==8&&server.authenticate("admin",apPassword.c_str());
}
static String sdJoin(const String& dir,const String& name){return dir=="/"?String("/")+name:dir+"/"+name;}
static bool sdNewNameValid(const String& dir,const String& name){
 if(!name.length()||name.length()>120||name.indexOf('/')>=0||name[0]==' '||name=="."||name=="..")return false;
 String lower=name;lower.toLowerCase();
 if(lower.startsWith(".mp-upload-"))return false;
 int dot=lower.indexOf('.');String base=dot<0?lower:lower.substring(0,dot);
 base.trim();
 if(base=="con"||base=="prn"||base=="aux"||base=="nul"||base=="clock$")return false;
 if(base.length()==4&&(base.startsWith("com")||base.startsWith("lpt"))&&base[3]>='0'&&base[3]<='9')return false;
 return sdPathValid(dir)&&sdPathValid(sdJoin(dir,name));
}
static bool sdDirectoryExists(const String& path){
 File dir=SD.open(path,FILE_READ);bool ok=dir&&dir.isDirectory();dir.close();return ok;
}
static bool sdSizeArg(const String& arg,uint32_t& size){
 if(!arg.length()||arg.length()>8)return false;
 uint32_t n=0;for(unsigned i=0;i<arg.length();i++){if(arg[i]<'0'||arg[i]>'9')return false;n=n*10+arg[i]-'0';if(n>sdTransferMax)return false;}
 size=n;return true;
}
static uint32_t sdAdminEpoch=0;
static void sdRefreshUsage(){++sdAdminEpoch;if(storageMounted)storageUsedBytes=SD.usedBytes();}
static void sdUploadDiscard(){
 if(sdUploadFile)sdUploadFile.close();
 if(sdUploadTemp.length()){
  if(SD.exists(sdUploadTemp)&&!SD.remove(sdUploadTemp))Serial.println("SD_TEMP_CLEANUP_FAILED");
  sdUploadTemp="";
 }
}
static void sdUploadReset(){
 sdUploadDiscard();sdUploadSeen=false;sdUploadComplete=false;sdUploadExpected=0;sdUploadWritten=0;
 sdUploadTarget="";sdUploadDir="";sdUploadName="";sdUploadNonce="";sdUploadCode=400;sdUploadMessage="";
}
static void sdUploadFail(int code,const char* message){
 sdUploadComplete=false;sdUploadCode=code;sdUploadMessage=message;sdUploadDiscard();
}
static void storageUploadData(){
 HTTPUpload& u=server.upload();
 if(u.status==UPLOAD_FILE_START){
  if(sdUploadSeen){sdUploadFail(400,"Only one file per request");return;}
  sdUploadSeen=true;
  if(!sdAuthorizedNoReply()){sdUploadFail(401,"Authentication required");return;}
  if(rebootAt||!setupNonce.length()||server.arg("nonce")!=setupNonce){sdUploadFail(403,"Forbidden");return;}
  if(!storageMounted){sdUploadFail(503,"SD not mounted");return;}
  sdUploadDir=server.arg("p");sdUploadName=server.arg("n");sdUploadNonce=server.arg("nonce");
  if(u.name!="file"||u.filename!="payload.bin"||!sdNewNameValid(sdUploadDir,sdUploadName)){sdUploadFail(400,"Invalid file or path");return;}
  if(!sdSizeArg(server.arg("size"),sdUploadExpected)){sdUploadFail(413,"Invalid size or exceeds 16 MiB");return;}
  if(!sdDirectoryExists(sdUploadDir)){sdUploadFail(404,"Directory not found");return;}
  sdUploadTarget=sdJoin(sdUploadDir,sdUploadName);
  if(SD.exists(sdUploadTarget)){sdUploadFail(409,"Destination already exists");return;}
  sdRefreshUsage();
  if(storageFree()<uint64_t(sdUploadExpected)+sdReserve){sdUploadFail(507,"Not enough free space");return;}
  for(unsigned i=0;i<4;i++){
   String candidate=sdJoin(sdUploadDir,".mp-upload-"+String(esp_random(),HEX)+".part");
   if(sdPathValid(candidate)&&!SD.exists(candidate)){sdUploadTemp=candidate;break;}
  }
  if(!sdUploadTemp.length()){sdUploadFail(500,"Temporary name unavailable");return;}
  sdUploadFile=SD.open(sdUploadTemp,FILE_WRITE);
  if(!sdUploadFile){sdUploadFail(500,"Temporary file open failed");return;}
  sdUploadCode=0;return;
 }
 if(u.status==UPLOAD_FILE_ABORTED){sdUploadFail(400,"Upload aborted");return;}
 if(sdUploadCode||!sdUploadSeen)return;
 if(u.status==UPLOAD_FILE_WRITE){
  if(!sdUploadFile||u.currentSize>sdUploadExpected-sdUploadWritten){sdUploadFail(413,"Uploaded size exceeds declared size");return;}
  if(sdUploadFile.write(u.buf,u.currentSize)!=u.currentSize){sdUploadFail(507,"SD write failed");return;}
  sdUploadWritten+=u.currentSize;delay(1);return;
 }
 if(u.status==UPLOAD_FILE_END){
  if(!sdUploadFile||u.totalSize!=sdUploadExpected||sdUploadWritten!=sdUploadExpected){sdUploadFail(400,"Incomplete upload");return;}
  sdUploadFile.flush();sdUploadFile.close();
  File verify=SD.open(sdUploadTemp,FILE_READ);
  bool ok=verify&&!verify.isDirectory()&&verify.size()==sdUploadExpected;verify.close();
  if(!ok){sdUploadFail(500,"Readback size verification failed");return;}
  sdUploadComplete=true;
 }
}
static void storageUploadFinish(){
 if(!setupAuthorized()){sdUploadReset();return;}
 if(rebootAt||!setupNonce.length()||server.arg("nonce")!=setupNonce){sdUploadReset();server.send(403,"text/plain","Forbidden");return;}
 if(!sdUploadSeen||sdUploadCode||!sdUploadComplete){
  int code=sdUploadCode?sdUploadCode:400;String message=sdUploadMessage.length()?sdUploadMessage:"Incomplete upload";
  sdUploadReset();server.send(code,"text/plain",message);return;
 }
 uint32_t expected=0;
 if(server.arg("p")!=sdUploadDir||server.arg("n")!=sdUploadName||server.arg("nonce")!=sdUploadNonce||!sdSizeArg(server.arg("size"),expected)||expected!=sdUploadExpected){
  sdUploadReset();server.send(400,"text/plain","Upload arguments changed");return;
 }
 if(SD.exists(sdUploadTarget)){sdUploadReset();server.send(409,"text/plain","Destination already exists");return;}
 if(!SD.rename(sdUploadTemp,sdUploadTarget)){sdUploadReset();server.send(500,"text/plain","Rename failed");return;}
 sdUploadTemp=""; // published; cleanup must never remove destination
 File verify=SD.open(sdUploadTarget,FILE_READ);
 bool ok=verify&&!verify.isDirectory()&&verify.size()==expected;verify.close();
 sdUploadReset();sdRefreshUsage();
 server.sendHeader("Cache-Control","no-store");
 server.send(ok?201:500,"text/plain",ok?"UPLOAD_OK=1\nBYTES="+String(expected):String("Published file verification failed; inspect SD before retry"));
}
static void storageMkdir(){
 if(!setupAuthorized())return;
 if(rebootAt||!setupNonce.length()||server.arg("nonce")!=setupNonce){server.send(403,"text/plain","Forbidden");return;}
 if(!storageMounted){server.send(503,"text/plain","SD not mounted");return;}
 String dir=server.arg("p"),name=server.arg("n");
 if(!sdNewNameValid(dir,name)){server.send(400,"text/plain","Invalid directory name");return;}
 if(!sdDirectoryExists(dir)){server.send(404,"text/plain","Parent directory not found");return;}
 String target=sdJoin(dir,name);
 if(SD.exists(target)){server.send(409,"text/plain","Destination already exists");return;}
 if(!SD.mkdir(target)||!sdDirectoryExists(target)){server.send(500,"text/plain","Directory creation failed");return;}
 sdRefreshUsage();server.sendHeader("Location","/files?p="+sdUrl(dir));server.send(303,"text/plain","");
}
static void sdHandleClient(){
 server.handleClient();
 // Arduino WebServer parses one complete request synchronously. If parsing
 // fails before the final handler, discard only this request's temp file.
 if(sdUploadSeen)sdUploadReset();
}
static String sdUploadControls(const String& path){
 String h="<fieldset><legend>"+String(webTr("Upload local file","Wyślij plik lokalny"))+"</legend>";
 h+="<form id='sd-upload'><input type=hidden id='sd-path' value='"+esc(path)+"'><input type=hidden id='sd-nonce' value='"+esc(setupNonce)+"'><input type=file id='sd-file' required><button id='sd-send'>"+webTr("Upload","Wyślij")+"</button></form><progress id='sd-progress' max=100 value=0></progress><pre id='sd-result' style='white-space:pre-wrap'></pre>";
 h+="<p>"+String(webTr("One file up to 16 MiB. No overwrite. Select a synced cloud or network file in the system picker if available.","Jeden plik do 16 MiB. Bez nadpisywania. Możesz wybrać plik z synchronizowanego dysku chmurowego lub sieciowego, jeśli system go udostępnia."))+"</p></fieldset>";
 h+="<form method=post action='/sd-mkdir'><fieldset><legend>"+String(webTr("New directory","Nowy katalog"))+"</legend><input type=hidden name=p value='"+esc(path)+"'><input type=hidden name=nonce value='"+esc(setupNonce)+"'><input name=n maxlength=120 required><button>"+webTr("Create","Utwórz")+"</button></fieldset></form>";
 h+=R"SDJS(<script>
(function(){
 const form=document.getElementById('sd-upload'),pick=document.getElementById('sd-file'),button=document.getElementById('sd-send'),progress=document.getElementById('sd-progress'),result=document.getElementById('sd-result');
 form.addEventListener('submit',function(e){
  e.preventDefault();const file=pick.files[0];if(!file)return;
  if(file.size>16*1024*1024){result.textContent='Limit: 16 MiB';return;}
  const q=new URLSearchParams({p:document.getElementById('sd-path').value,n:file.name,nonce:document.getElementById('sd-nonce').value,size:String(file.size)});
  const data=new FormData();data.append('file',file,'payload.bin');
  const x=new XMLHttpRequest();button.disabled=true;pick.disabled=true;progress.value=0;result.textContent='Uploading / Przesyłanie...';
  x.open('POST','/sd-upload?'+q.toString());x.timeout=300000;
  x.upload.onprogress=function(e){if(e.lengthComputable){progress.value=Math.min(99,Math.floor(e.loaded/e.total*100));}};
  function finish(message){button.disabled=false;pick.disabled=false;result.textContent=message;}
  x.onload=function(){if(x.status===201){progress.value=100;finish(x.responseText);setTimeout(function(){location.reload();},1200);}else finish('HTTP '+x.status+': '+x.responseText);};
  x.onerror=function(){finish('Connection error / Błąd połączenia. Inspect directory before retry.');};
  x.ontimeout=function(){finish('Timeout. Inspect directory before retry.');};
  x.onabort=function(){finish('Aborted / Przerwano');};
  x.send(data);
 });
})();
</script>)SDJS";
 return h;
}

// Narrow USB maintenance protocol, executed on the main task.
// No arbitrary command execution or paths; never overwrite a directory.
static void sdSerialMoveBooks(bool move){
 Serial.println(move?"MP_SD_MOVE_BEGIN":"MP_SD_CHECK_BEGIN");
 if(!storageMounted||rebootAt||!sdDirectoryExists("/multipanel")){
  Serial.println("MP_SD_ERROR=NOT_READY");Serial.println("MP_SD_END=ERROR");return;
 }
 const char* names[]={"books","images","documents"};
 String src[3],dst[3];bool pending[3]={false,false,false},moved[3]={false,false,false};
 for(int i=0;i<3;i++){
  src[i]=String("/")+names[i];dst[i]=String("/multipanel/")+names[i];
  bool se=SD.exists(src[i]),de=SD.exists(dst[i]);
  if(se&&!de&&sdDirectoryExists(src[i])){pending[i]=true;Serial.printf("MP_SD_PENDING=%s\n",names[i]);}
  else if(!se&&de&&sdDirectoryExists(dst[i])){Serial.printf("MP_SD_ALREADY=%s\n",names[i]);}
  else{Serial.printf("MP_SD_ERROR=PATH_CONFLICT:%s\n",names[i]);Serial.println("MP_SD_END=ERROR");return;}
 }
 if(!move){Serial.println("MP_SD_END=OK");return;}
 bool ok=true;
 for(int i=0;i<3;i++){
  if(!pending[i])continue;
  if(SD.exists(dst[i])||!SD.rename(src[i],dst[i])){ok=false;Serial.printf("MP_SD_ERROR=RENAME:%s\n",names[i]);break;}
  moved[i]=true;
  if(SD.exists(src[i])||!sdDirectoryExists(dst[i])){ok=false;Serial.printf("MP_SD_ERROR=VERIFY:%s\n",names[i]);break;}
  Serial.printf("MP_SD_MOVED=%s\n",names[i]);
 }
 if(ok){for(int i=0;i<3;i++)if(SD.exists(src[i])||!sdDirectoryExists(dst[i])){ok=false;Serial.printf("MP_SD_ERROR=FINAL_VERIFY:%s\n",names[i]);}}
 if(!ok){
  for(int i=2;i>=0;i--)if(moved[i]){
   bool restored=!SD.exists(src[i])&&SD.rename(dst[i],src[i])&&sdDirectoryExists(src[i])&&!SD.exists(dst[i]);
   Serial.printf("MP_SD_ROLLBACK=%s:%s\n",names[i],restored?"OK":"ERROR");
  }
  sdRefreshUsage();Serial.println("MP_SD_END=ERROR");return;
 }
 sdRefreshUsage();Serial.println("MP_SD_MIGRATION_OK=1");Serial.println("MP_SD_END=OK");
}
// Bounded USB library import. Only direct children of the three library
// directories, ASCII names, no overwriting or arbitrary file deletion.
static constexpr uint32_t usbPutMax=2UL*1024*1024;
static File usbPutFile;
static String usbPutTmp,usbPutTarget,usbPutHash;
static uint32_t usbPutExpected=0,usbPutWritten=0,usbPutAt=0;
static bool usbPutActive=false;
static int usbHex(char c){
 if(c>='0'&&c<='9')return c-'0';
 if(c>='a'&&c<='f')return c-'a'+10;
 if(c>='A'&&c<='F')return c-'A'+10;
 return -1;
}
static bool usbHashFile(const String& path,uint32_t expected,String& hash){
 File f=SD.open(path,FILE_READ);
 if(!f||f.isDirectory()||f.size()!=expected){f.close();return false;}
 mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
 bool ok=mbedtls_sha256_starts_ret(&ctx,0)==0;
 uint8_t buf[1024],out[32];uint32_t read=0;
 while(ok&&read<expected){
  size_t want=min(uint32_t(sizeof(buf)),expected-read);
  size_t n=f.read(buf,want);if(n!=want){ok=false;break;}
  ok=mbedtls_sha256_update_ret(&ctx,buf,n)==0;read+=n;delay(1);
 }
 if(ok)ok=mbedtls_sha256_finish_ret(&ctx,out)==0;
 mbedtls_sha256_free(&ctx);f.close();
 if(!ok)return false;
 char hex[65];for(int i=0;i<32;i++)snprintf(hex+i*2,3,"%02x",out[i]);
 hash=hex;return true;
}
static void usbPutClean(){
 usbPutFile.close();
 if(usbPutTmp.length()&&SD.exists(usbPutTmp)&&!SD.remove(usbPutTmp))Serial.println("MP_PUT_TEMP_CLEANUP_FAILED");
 usbPutTmp="";usbPutTarget="";usbPutHash="";usbPutActive=false;usbPutExpected=0;usbPutWritten=0;
}
static void usbPutError(const char* reason){usbPutClean();Serial.printf("MP_PUT_ERROR=%s\n",reason);}
static bool usbLibraryPath(const String& path){
 if(!sdPathValid(path))return false;
 int pos=path.lastIndexOf('/');if(pos<1)return false;
 String dir=path.substring(0,pos),name=path.substring(pos+1);
 if(dir!="/multipanel/books"&&dir!="/multipanel/images"&&dir!="/multipanel/documents")return false;
 if(!sdNewNameValid(dir,name)||name[0]=='.')return false;
 for(unsigned i=0;i<name.length();i++){
  char c=name[i];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_'))return false;
 }
 return true;
}
static void usbPutBegin(const String& args){
 if(usbPutActive){usbPutError("TRANSFER_ALREADY_ACTIVE");return;}
 if(!storageMounted||rebootAt||setupActive){usbPutError("NOT_READY");return;}
 int i=args.indexOf(' '),j=args.indexOf(' ',i+1);
 if(i<=0||j<=i+1){usbPutError("ARGUMENTS");return;}
 String path=args.substring(0,i),size=args.substring(i+1,j),hash=args.substring(j+1);
 uint32_t bytes=0;
 if(!usbLibraryPath(path)||!sdSizeArg(size,bytes)||bytes>usbPutMax||hash.length()!=64){usbPutError("ARGUMENTS");return;}
 for(unsigned k=0;k<hash.length();k++)if(usbHex(hash[k])<0){usbPutError("HASH");return;}
 hash.toLowerCase();String dir=path.substring(0,path.lastIndexOf('/'));
 if(!sdDirectoryExists(dir)){usbPutError("DIRECTORY_MISSING");return;}
 if(SD.exists(path)){
  String actual;if(usbHashFile(path,bytes,actual)&&actual==hash){Serial.println("MP_PUT_SKIP="+actual);return;}
  usbPutError("DESTINATION_EXISTS");return;
 }
 sdRefreshUsage();if(storageFree()<uint64_t(bytes)+sdReserve){usbPutError("FREE_SPACE");return;}
 for(int n=0;n<4;n++){
  String p=sdJoin(dir,".mp-upload-"+String(esp_random(),HEX)+".part");
  if(sdPathValid(p)&&!SD.exists(p)){usbPutTmp=p;break;}
 }
 if(!usbPutTmp.length()){usbPutError("TEMP_NAME");return;}
 usbPutFile=SD.open(usbPutTmp,FILE_WRITE);if(!usbPutFile){usbPutError("TEMP_OPEN");return;}
 usbPutTarget=path;usbPutHash=hash;usbPutExpected=bytes;usbPutWritten=0;usbPutAt=millis();usbPutActive=true;
 Serial.println("MP_PUT_READY");
}
static void usbPutData(const String& hex){
 if(!usbPutActive){usbPutError("NOT_ACTIVE");return;}
 if(!hex.length()||hex.length()>1024||hex.length()%2||hex.length()/2>usbPutExpected-usbPutWritten){usbPutError("CHUNK_SIZE");return;}
 uint8_t buf[512];unsigned n=hex.length()/2;
 for(unsigned i=0;i<n;i++){int a=usbHex(hex[i*2]),b=usbHex(hex[i*2+1]);if(a<0||b<0){usbPutError("CHUNK_HEX");return;}buf[i]=uint8_t((a<<4)|b);}
 if(usbPutFile.write(buf,n)!=n){usbPutError("WRITE");return;}
 usbPutWritten+=n;usbPutAt=millis();Serial.printf("MP_PUT_ACK=%lu\n",(unsigned long)usbPutWritten);
}
static void usbPutEnd(){
 if(!usbPutActive||usbPutWritten!=usbPutExpected){usbPutError("SIZE");return;}
 usbPutFile.flush();usbPutFile.close();
 String actual;
 if(!usbHashFile(usbPutTmp,usbPutExpected,actual)||actual!=usbPutHash){usbPutError("TEMP_SHA256");return;}
 if(SD.exists(usbPutTarget)||!SD.rename(usbPutTmp,usbPutTarget)){usbPutError("PUBLISH");return;}
 usbPutTmp=""; // do not delete a published file on verification failure
 if(!usbHashFile(usbPutTarget,usbPutExpected,actual)||actual!=usbPutHash){usbPutError("PUBLISHED_SHA256_INSPECT_SD");return;}
 usbPutClean();sdRefreshUsage();Serial.println("MP_PUT_OK="+actual);
}

// Common SD administration. No recursive deletion or replacement.
// Resolve every existing path segment by its listed name, not FAT aliases.
static bool sdAdminCanonical(const String& path){
 if(!sdPathValid(path))return false;
 if(path=="/")return sdDirectoryExists("/");
 String current="/";
 unsigned start=1;
 while(start<path.length()){
  int slash=path.indexOf('/',start);if(slash<0)slash=path.length();
  String name=path.substring(start,slash),lower=name;lower.toLowerCase();
  if(lower.startsWith(".mp-upload-")||!sdNewNameValid(current,name))return false;
  File dir=SD.open(current,FILE_READ);if(!dir||!dir.isDirectory()){dir.close();return false;}
  bool found=false;unsigned count=0;
  while(count++<512){
   File e=dir.openNextFile();if(!e)break;
   String actual=e.name();int pos=actual.lastIndexOf('/');if(pos>=0)actual=actual.substring(pos+1);
   bool matches=actual==name;bool folder=e.isDirectory();e.close();
   if(matches){found=(slash==(int)path.length()||folder);break;}
   if(count%32==0)delay(1);
  }
  dir.close();if(!found)return false;
  current=sdJoin(current,name);start=slash+1;
 }
 return true;
}
static bool sdAdminProtected(const String& path){
 String p=path;p.toLowerCase();
 return p=="/"||p=="/multipanel"||p=="/multipanel/storage-test.txt"||p=="/multipanel/aprs"||p.startsWith("/multipanel/aprs/");
}
static bool sdAdminNewPath(const String& path){
 if(!sdPathValid(path)||path=="/"||sdAdminProtected(path))return false;
 int slash=path.lastIndexOf('/');String dir=slash==0?"/":path.substring(0,slash),name=path.substring(slash+1);
 return sdAdminCanonical(dir)&&sdDirectoryExists(dir)&&sdNewNameValid(dir,name);
}
static const char* sdAdminMkdir(const String& path){
 if(!storageMounted||rebootAt)return "NOT_READY";
 if(!sdAdminNewPath(path))return "INVALID_PATH";
 if(SD.exists(path))return "DESTINATION_EXISTS";
 if(!SD.mkdir(path)||!sdDirectoryExists(path))return "MKDIR_FAILED";
 sdRefreshUsage();return nullptr;
}
static const char* sdAdminMove(const String& src,const String& dst){
 if(!storageMounted||rebootAt)return "NOT_READY";
 if(sdAdminProtected(src)||!sdAdminCanonical(src)||!sdAdminNewPath(dst))return "INVALID_PATH";
 String from=src,to=dst;from.toLowerCase();to.toLowerCase();
 if(to==from||to.startsWith(from+"/")||SD.exists(dst))return "DESTINATION_EXISTS_OR_INSIDE_SOURCE";
 File f=SD.open(src,FILE_READ);if(!f)return "SOURCE_MISSING";
 bool folder=f.isDirectory();size_t bytes=f.size();f.close();
 if(!SD.rename(src,dst))return "MOVE_FAILED";
 File verify=SD.open(dst,FILE_READ);bool ok=verify&&verify.isDirectory()==folder&&(folder||verify.size()==bytes)&&!SD.exists(src);verify.close();
 if(!ok){
  // Only attempt rollback if it cannot replace an existing source.
  bool restored=!SD.exists(src)&&SD.exists(dst)&&SD.rename(dst,src)&&SD.exists(src)&&!SD.exists(dst);
  return restored?"VERIFY_FAILED_ROLLBACK_OK":"VERIFY_FAILED_INSPECT_SD";
 }
 sdRefreshUsage();return nullptr;
}
static const char* sdAdminRemove(const String& path){
 if(!storageMounted||rebootAt)return "NOT_READY";
 if(sdAdminProtected(path)||!sdAdminCanonical(path))return "INVALID_PATH";
 File f=SD.open(path,FILE_READ);if(!f)return "SOURCE_MISSING";
 bool folder=f.isDirectory();
 if(folder){File child=f.openNextFile();bool nonempty=bool(child);child.close();if(nonempty){f.close();return "DIRECTORY_NOT_EMPTY";}}
 f.close();
 bool ok=folder?SD.rmdir(path):SD.remove(path);
 if(!ok||SD.exists(path))return "DELETE_FAILED_INSPECT_SD";
 sdRefreshUsage();return nullptr;
}
static String sdParent(const String& path){int slash=path.lastIndexOf('/');return slash<=0?String("/"):path.substring(0,slash);}
static void storageManage(){
 if(!setupAuthorized())return;
 if(!storageMounted){server.send(503,"text/plain","SD not mounted");return;}
 String path=server.arg("p");
 if(sdAdminProtected(path)||!sdAdminCanonical(path)){server.send(400,"text/plain","Invalid or protected path");return;}
 String h="<!doctype html><html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>"+String(webTr("SD management","Zarządzanie kartą SD"))+"</title><style>body{font:16px system-ui;max-width:680px;margin:24px auto;padding:12px}fieldset{margin:16px 0}input:not([type=checkbox]){width:95%;padding:8px}button{padding:8px}</style><h1>"+String(webTr("Manage item","Zarządzaj elementem"))+"</h1><p><a href='/files?p="+sdUrl(sdParent(path))+"'>"+webTr("Back","Wróć")+"</a></p><p>"+esc(path)+"</p>";
 String hidden="<input type=hidden name=p value='"+esc(path)+"'><input type=hidden name=nonce value='"+esc(setupNonce)+"'>";
 h+="<form method=post action='/sd-move'><fieldset><legend>"+String(webTr("Move / rename","Przenieś / zmień nazwę"))+"</legend>"+hidden+"<label>"+webTr("Full destination path","Pełna ścieżka docelowa")+"<input name=dst maxlength=240 required value='"+esc(path)+"'></label><p>"+webTr("Destination must not exist.","Miejsce docelowe nie może istnieć.")+"</p><button>"+webTr("Move","Przenieś")+"</button></fieldset></form>";
 h+="<form method=post action='/sd-delete'><fieldset><legend>"+String(webTr("Delete","Usuń"))+"</legend>"+hidden+"<p>"+webTr("Permanent deletion of one file or an empty directory.","Trwałe usunięcie jednego pliku lub pustego katalogu.")+"</p><label><input type=checkbox name=confirm value=DELETE required> "+webTr("I confirm deletion","Potwierdzam usunięcie")+"</label><p><button>"+webTr("Delete","Usuń")+"</button></p></fieldset></form></html>";
 server.sendHeader("Cache-Control","no-store");server.send(200,"text/html; charset=utf-8",h);
}
static void storageMove(){
 if(!setupAuthorized())return;
 if(rebootAt||!setupNonce.length()||server.arg("nonce")!=setupNonce){server.send(403,"text/plain","Forbidden");return;}
 String src=server.arg("p"),dst=server.arg("dst");
 const char* error=sdAdminMove(src,dst);if(error){server.send(409,"text/plain",error);return;}
 server.sendHeader("Location","/files?p="+sdUrl(sdParent(dst)));server.send(303,"text/plain","");
}
static void storageDelete(){
 if(!setupAuthorized())return;
 if(rebootAt||!setupNonce.length()||server.arg("nonce")!=setupNonce||server.arg("confirm")!="DELETE"){server.send(403,"text/plain","Confirmation required");return;}
 String path=server.arg("p");const char* error=sdAdminRemove(path);
 if(error){server.send(409,"text/plain",error);return;}
 server.sendHeader("Location","/files?p="+sdUrl(sdParent(path)));server.send(303,"text/plain","");
}

// SD lifecycle is serialized on the main task; never stop shared SPI.
static const char* sdLifecycle(bool mount){
 if(rebootAt||usbPutActive||sdUploadSeen)return "BUSY";
 ++sdAdminEpoch;
 if(mount){
  if(!storageMounted){storageInit(false);cacheMediaChanged();}
  if(!storageMounted){localeRedraw=true;return "MOUNT_FAILED";}
 }else {bool ok=storageUnmount();cacheMediaChanged();if(!ok){localeRedraw=true;return "UNMOUNT_FAILED";}}
 localeRedraw=true;return nullptr;
}
static bool sdTempName(const String& n){
 if(!n.startsWith(".mp-upload-")||!n.endsWith(".part")||n.length()<17||n.length()>24)return false;
 for(unsigned i=11;i<n.length()-5;i++){char c=n[i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;}
 return true;
}
// Only the exact enumerated regular file with the reserved upload name.
// Parent resolution rejects aliases; never remove directories or ordinary files.
static bool sdTempExists(const String& path){
 if(!sdPathValid(path)||path=="/")return false;
 String parent=sdParent(path),name=path.substring(path.lastIndexOf('/')+1);
 if(!sdTempName(name)||!sdAdminCanonical(parent))return false;
 File d=SD.open(parent,FILE_READ);if(!d||!d.isDirectory()){d.close();return false;}
 bool found=false;
 for(unsigned i=0;i<512;i++){
  File e=d.openNextFile();if(!e)break;
  String actual=e.name();int slash=actual.lastIndexOf('/');if(slash>=0)actual=actual.substring(slash+1);
  found=actual==name&&!e.isDirectory();e.close();if(found)break;if(i%32==0)delay(1);
 }
 d.close();return found;
}
static const char* sdTempRemove(const String& path){
 if(!storageMounted||rebootAt||usbPutActive||sdUploadSeen)return "NOT_READY_OR_BUSY";
 if(!sdTempExists(path))return "NOT_A_LISTED_TEMP_FILE";
 if(!SD.remove(path)||SD.exists(path))return "DELETE_FAILED_INSPECT_SD";
 sdRefreshUsage();return nullptr;
}
static void storageLifecyclePost(){
 if(!setupAuthorized())return;
 if(!setupNonce.length()||server.arg("nonce")!=setupNonce){server.send(403,"text/plain","Forbidden");return;}
 String action=server.arg("action");
 if(action!="mount"&&action!="unmount"){server.send(400,"text/plain","Invalid action");return;}
 const char* error=sdLifecycle(action=="mount");
 if(error){server.send(409,"text/plain",error);return;}
 server.sendHeader("Location","/storage");server.send(303,"text/plain","");
}
static void storageTempConfirm(){
 if(!setupAuthorized())return;
 String path=server.arg("p");
 if(!storageMounted||!sdTempExists(path)){server.send(404,"text/plain","Temporary file not found");return;}
 String h="<!doctype html><html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><h1>"+String(webTr("Interrupted upload candidate","Pozostalość transferu"))+"</h1><p>"+esc(path)+"</p><p>"+webTr("Reserved temporary filename. Inspect before deleting.","Zastrzeżona nazwa tymczasowa. Sprawdź przed usunięciem.")+"</p><p><a href='/files?p="+sdUrl(sdParent(path))+"'>"+webTr("Back","Wróć")+"</a></p><form method=post action='/sd-temp-delete'><input type=hidden name=p value='"+esc(path)+"'><input type=hidden name=nonce value='"+esc(setupNonce)+"'><label><input type=checkbox name=confirm value=DELETE required> "+webTr("Delete this temporary file only","Usuń tylko ten plik tymczasowy")+"</label><button>"+webTr("Delete","Usuń")+"</button></form></html>";
 server.sendHeader("Cache-Control","no-store");server.send(200,"text/html; charset=utf-8",h);
}
static void storageTempDelete(){
 if(!setupAuthorized())return;
 if(!setupNonce.length()||server.arg("nonce")!=setupNonce||server.arg("confirm")!="DELETE"){server.send(403,"text/plain","Confirmation required");return;}
 String path=server.arg("p");const char* error=sdTempRemove(path);if(error){server.send(409,"text/plain",error);return;}
 server.sendHeader("Location","/files?p="+sdUrl(sdParent(path)));server.send(303,"text/plain","");
}

// USB path arguments use percent encoding (UTF-8 bytes), one token each.
// GET returns bounded hex data; the caller verifies a separate SHA256 result.
static bool usbDecodePath(const String& encoded,String& path){
 path="";if(!encoded.length()||encoded.length()>720)return false;
 for(unsigned i=0;i<encoded.length();i++){
  char c=encoded[i];if(c=='%'){
   if(i+2>=encoded.length())return false;
   int a=usbHex(encoded[i+1]),b=usbHex(encoded[i+2]);if(a<0||b<0)return false;
   c=char((a<<4)|b);i+=2;
  }
  if(!c)return false;path+=c;
 }
 return sdPathValid(path);
}
static bool usbNumber(const String& text,uint32_t& n){
 if(!text.length()||text.length()>8)return false;n=0;
 for(unsigned i=0;i<text.length();i++){if(text[i]<'0'||text[i]>'9')return false;n=n*10+text[i]-'0';}
 return true;
}
static void usbAdminResult(const char* error){
 if(error){Serial.printf("MP_SD_ERROR=%s\n",error);Serial.println("MP_SD_END=ERROR");}
 else Serial.println("MP_SD_END=OK");
}
static void usbSdInfo(){
 if(storageMounted)sdRefreshUsage();
 Serial.printf("MP_SD_MOUNTED=%d\nMP_SD_TEST_OK=%d\n",storageMounted?1:0,storageVerified?1:0);
 Serial.printf("MP_SD_CARD_BYTES=%llu\nMP_SD_TOTAL_BYTES=%llu\nMP_SD_USED_BYTES=%llu\nMP_SD_FREE_BYTES=%llu\n",
 (unsigned long long)storageCardBytes,(unsigned long long)storageTotalBytes,(unsigned long long)storageUsedBytes,(unsigned long long)storageFree());
 Serial.println("MP_SD_STATUS="+storageStatus);usbAdminResult(nullptr);
}
static bool usbListDir(const String& path,bool tree,unsigned depth,unsigned& remaining,bool& truncated){
 File dir=SD.open(path,FILE_READ);if(!dir||!dir.isDirectory()){dir.close();return false;}
 bool ok=true;
 while(true){
  File e=dir.openNextFile();if(!e)break;
  if(!remaining){truncated=true;e.close();break;}
  --remaining;
  String name=e.name();int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);
  String child=sdJoin(path,name);bool folder=e.isDirectory();size_t bytes=e.size();e.close();
  if(!sdPathValid(child)){truncated=true;continue;}
  Serial.printf("MP_SD_ENTRY=%c,%lu,%s\n",folder?'D':'F',(unsigned long)bytes,sdUrl(child).c_str());
  if(tree&&folder){
   if(depth>=3){truncated=true;}
   else if(!usbListDir(child,true,depth+1,remaining,truncated)){ok=false;break;}
  }
  if(!remaining){truncated=true;break;}
  delay(1);
 }
 dir.close();return ok;
}
static void usbSdList(const String& encoded,bool tree){
 String path;if(!usbDecodePath(encoded,path)||!sdAdminCanonical(path)){usbAdminResult("INVALID_PATH");return;}
 unsigned remaining=200;bool truncated=false;
 bool ok=usbListDir(path,tree,0,remaining,truncated);
 Serial.printf("MP_SD_LIST_COUNT=%u\nMP_SD_LIST_TRUNCATED=%u\n",200-remaining,truncated?1:0);
 usbAdminResult(ok?nullptr:"LIST_FAILED");
}
static void usbSdHash(const String& encoded){
 String path;if(!usbDecodePath(encoded,path)||!sdAdminCanonical(path)){usbAdminResult("INVALID_PATH");return;}
 File f=SD.open(path,FILE_READ);if(!f||f.isDirectory()||f.size()>usbPutMax){f.close();usbAdminResult("FILE_MISSING_OR_SIZE_LIMIT");return;}
 uint32_t size=f.size();f.close();String hash;
 if(!usbHashFile(path,size,hash)){usbAdminResult("HASH_FAILED");return;}
 Serial.printf("MP_SD_SHA256=%s\nMP_SD_BYTES=%lu\n",hash.c_str(),(unsigned long)size);usbAdminResult(nullptr);
}
static void usbSdGet(const String& args){
 int i=args.indexOf(' '),j=args.indexOf(' ',i+1);String path;uint32_t offset=0,count=0;
 if(i<1||j<=i+1||!usbDecodePath(args.substring(0,i),path)||!usbNumber(args.substring(i+1,j),offset)||!usbNumber(args.substring(j+1),count)||count<1||count>512||!sdAdminCanonical(path)){usbAdminResult("INVALID_ARGUMENTS");return;}
 File f=SD.open(path,FILE_READ);
 if(!f||f.isDirectory()||f.size()>usbPutMax||offset>f.size()){f.close();usbAdminResult("FILE_OR_OFFSET");return;}
 uint32_t size=f.size(),want=min(count,size-offset);uint8_t buf[512];
 if(want&&(!f.seek(offset)||f.read(buf,want)!=want)){f.close();usbAdminResult("READ_FAILED");return;}
 f.close();
 char hex[1025];const char* digits="0123456789abcdef";
 for(unsigned k=0;k<want;k++){hex[2*k]=digits[buf[k]>>4];hex[2*k+1]=digits[buf[k]&15];}hex[2*want]=0;
 Serial.printf("MP_SD_GET=%lu,%lu,%s\n",(unsigned long)offset,(unsigned long)size,hex);usbAdminResult(nullptr);
}
static void usbSdTempList(const String& encoded){
 String path;if(!usbDecodePath(encoded,path)||!sdAdminCanonical(path)){usbAdminResult("INVALID_PATH");return;}
 File d=SD.open(path,FILE_READ);if(!d||!d.isDirectory()){d.close();usbAdminResult("NOT_DIRECTORY");return;}
 unsigned count=0,scanned=0;bool truncated=false;
 while(true){
  File e=d.openNextFile();if(!e)break;
  if(scanned>=512){e.close();truncated=true;break;}
  scanned++;
  String name=e.name();int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);
  if(!e.isDirectory()&&sdTempName(name)){
   Serial.printf("MP_SD_TEMP=%lu,%s\n",(unsigned long)e.size(),sdUrl(sdJoin(path,name)).c_str());count++;
  }
  e.close();delay(1);
 }
 d.close();Serial.printf("MP_SD_TEMP_COUNT=%u\nMP_SD_TEMP_TRUNCATED=%u\n",count,truncated?1:0);usbAdminResult(nullptr);
}

static bool usbSdAdmin(const String& line){
 if(!line.startsWith("MP SD "))return false;
 String cmd=line.substring(6);
 if(cmd=="INFO"){usbSdInfo();return true;}
 if(cmd=="MOUNT"||cmd=="UNMOUNT"){usbAdminResult(sdLifecycle(cmd=="MOUNT"));return true;}
 if(!storageMounted||rebootAt){usbAdminResult("NOT_READY");return true;}
 if(cmd.startsWith("LS ")){usbSdList(cmd.substring(3),false);return true;}
 if(cmd.startsWith("TREE ")){usbSdList(cmd.substring(5),true);return true;}
 if(cmd.startsWith("SHA256 ")){usbSdHash(cmd.substring(7));return true;}
 if(cmd.startsWith("GET ")){usbSdGet(cmd.substring(4));return true;}
 String path;
 if(cmd.startsWith("TEMP LS ")){usbSdTempList(cmd.substring(8));return true;}
 if(cmd.startsWith("TEMP RM ")){
  String args=cmd.substring(8);int split=args.lastIndexOf(' ');
  usbAdminResult(split>0&&args.substring(split+1)=="DELETE"&&usbDecodePath(args.substring(0,split),path)?sdTempRemove(path):"CONFIRMATION_REQUIRED");return true;
 }
 if(cmd.startsWith("MKDIR ")){
  usbAdminResult(usbDecodePath(cmd.substring(6),path)?sdAdminMkdir(path):"INVALID_PATH");return true;
 }
 if(cmd.startsWith("MV ")){
  String args=cmd.substring(3),dst;int split=args.indexOf(' ');
  usbAdminResult(split>0&&usbDecodePath(args.substring(0,split),path)&&usbDecodePath(args.substring(split+1),dst)?sdAdminMove(path,dst):"INVALID_ARGUMENTS");return true;
 }
 if(cmd.startsWith("RM ")){
  String args=cmd.substring(3);int split=args.lastIndexOf(' ');
  usbAdminResult(split>0&&args.substring(split+1)=="DELETE"&&usbDecodePath(args.substring(0,split),path)?sdAdminRemove(path):"CONFIRMATION_REQUIRED");return true;
 }
 usbAdminResult("UNKNOWN_COMMAND");return true;
}

static void pocketTestCommand(const char* command);
static void powerDiagnostics();
static void systemDiagnostics();
static void powerHistoryCsv();
static bool pocketStartRehearsal();
static void sdSerialPoll(){
 static char line[1200];static size_t len=0;static bool overflow=false;
 if(usbPutActive&&millis()-usbPutAt>30000UL){usbPutError("TIMEOUT");len=0;overflow=false;}
 for(unsigned i=0;i<2048&&Serial.available();i++){
  int c=Serial.read();if(c<0)break;
  if(c=='\r')continue;
  if(c=='\n'){
   if(!overflow){
    line[len]=0;
    if(!strcmp(line,"MP SD PUT ABORT")){usbPutClean();Serial.println("MP_PUT_ABORTED");}
    else if(!strncmp(line,"MP SD PUT BEGIN ",16))usbPutBegin(String(line+16));
    else if(!strncmp(line,"MP SD PUT DATA ",15))usbPutData(String(line+15));
    else if(!strcmp(line,"MP SD PUT END"))usbPutEnd();
    else if(usbPutActive)usbPutError("COMMAND_DURING_TRANSFER");
    else if(!strcmp(line,"MP SD CHECK LIBRARY"))sdSerialMoveBooks(false);
    else if(!strcmp(line,"MP SD MOVE LIBRARY"))sdSerialMoveBooks(true);
    else if(!strcmp(line,"MP CLOCK INFO"))panelClockDiagnostics();
    else if(!strcmp(line,"MP VERSION"))Serial.println("MP_VERSION=0.6.6-webcontrol1");
    else if(!strcmp(line,"MP POCKET REHEARSE")){if(pocketStartRehearsal()){len=0;overflow=false;return;}Serial.println("MP_POCKET_REHEARSE=REFUSED");}
    else if(!strcmp(line,"MP POCKET SAVE")||!strcmp(line,"MP POCKET CHECK")||!strcmp(line,"MP POCKET RESTORE"))pocketTestCommand(line);
    else if(!strcmp(line,"MP POWER INFO"))powerDiagnostics();
    else if(!strcmp(line,"MP SYSTEM INFO"))systemDiagnostics();
    else if(!strcmp(line,"MP POWER CSV"))powerHistoryCsv();
    else if(!strcmp(line,"MP APRS CACHE INFO")){Serial.println(cacheDiagnostics());Serial.println("MP_APRS_END=OK");}
    else if(!strcmp(line,"MP APRS CACHE SAVE")){if(!rebootAt&&!setupActive)cacheService(true);Serial.println(cacheDiagnostics());Serial.println("MP_APRS_END=OK");}
    else usbSdAdmin(String(line));
   }
   len=0;overflow=false;continue;
  }
  if(c<32||c>126||len>=sizeof(line)-1){overflow=true;continue;}
  if(!overflow)line[len++]=char(c);
 }
}

static unsigned galleryFormat(const String& path);
static void storageBrowse(){
 if(!setupAuthorized())return;
 if(!storageMounted){server.send(503,"text/plain","SD not mounted");return;}
 String path=server.hasArg("p")?server.arg("p"):"/";
 if(!sdPathValid(path)){server.send(400,"text/plain","Invalid SD path");return;}
 String pageArg=server.hasArg("page")?server.arg("page"):"0";
 if(!pageArg.length()||pageArg.length()>3){server.send(400,"text/plain","Invalid page");return;}
 for(unsigned i=0;i<pageArg.length();i++)if(pageArg[i]<'0'||pageArg[i]>'9'){server.send(400,"text/plain","Invalid page");return;}
 unsigned pg=pageArg.toInt();if(pg>100){server.send(400,"text/plain","Page limit");return;}
 File dir=SD.open(path,FILE_READ);
 if(!dir||!dir.isDirectory()){dir.close();server.send(404,"text/plain","Directory not found");return;}
 String h="<!doctype html><html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>"+String(webTr("SD files","Pliki SD"))+"</title><style>body{font:16px system-ui;max-width:850px;margin:24px auto;padding:12px}table{border-collapse:collapse;width:100%}td,th{padding:8px;text-align:left;border-bottom:1px solid #bbb;overflow-wrap:anywhere}</style><h1>"+String(webTr("SD card","Karta SD"))+"</h1><p><a href='/'>"+String(webTr("SETUP","USTAWIENIA"))+"</a> | <a href='/storage'>"+String(webTr("STORAGE","PAMIĘĆ"))+"</a> | <a href='/files'>/</a></p><p>"+esc(path)+"</p>";
 if(path!="/"){int slash=path.lastIndexOf('/');String parent=slash==0?"/":path.substring(0,slash);h+="<p><a href='/files?p="+sdUrl(parent)+"'>..</a></p>";}
 h+="<table><tr><th>"+String(webTr("Name","Nazwa"))+"</th><th>"+webTr("Bytes","Bajty")+"</th><th>"+webTr("Action","Operacja")+"</th></tr>";
 unsigned index=0,listed=0;bool more=false;
 while(true){
  File entry=dir.openNextFile();if(!entry)break;
  if(index++<pg*30U){entry.close();if(index%32==0)delay(1);continue;}
  if(listed>=30){more=true;entry.close();break;}
  String name=entry.name();int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);
  String child=(path=="/"?String("/"):path+"/")+name;
  bool folder=entry.isDirectory();
  if(sdPathValid(child)){
   h+="<tr><td>"+esc(name)+(folder?"/":"")+"</td><td>"+(folder?String("-"):String((unsigned long)entry.size()))+"</td><td><a href='"+(folder?String("/files?p="):String("/sd-download?p="))+sdUrl(child)+"'>"+(folder?webTr("Open","Otwórz"):webTr("Download","Pobierz"))+"</a>";
   if(!folder&&galleryFormat(child)&&entry.size()<=2UL*1024*1024&&!sdAdminProtected(child)&&!sdTempName(name))h+=" | <a href='/saver?p="+sdUrl(child)+"'>"+webTr("Screensaver","Wygaszacz")+"</a>";
   if(!folder&&sdTempName(name))h+=" | <a href='/sd-temp?p="+sdUrl(child)+"'>"+webTr("Temporary upload","Plik tymczasowy")+"</a>";
   else if(!sdAdminProtected(child))h+=" | <a href='/sd-manage?p="+sdUrl(child)+"'>"+webTr("Manage","Zarządzaj")+"</a>";
   h+="</td></tr>";
  }
  listed++;entry.close();
 }
 dir.close();h+="</table><p>";
 if(pg)h+="<a href='/files?p="+sdUrl(path)+"&amp;page="+String(pg-1)+"'>"+webTr("Previous","Poprzednia")+"</a> ";
 if(more&&pg<100)h+="<a href='/files?p="+sdUrl(path)+"&amp;page="+String(pg+1)+"'>"+webTr("Next","Następna")+"</a>";
 h+="</p><p>"+String(webTr("Transfer limit: 16 MiB per file.","Limit transferu: 16 MiB na plik."))+"</p>"+sdUploadControls(path)+"</html>";
 server.sendHeader("Cache-Control","no-store");server.send(200,"text/html; charset=utf-8",h);
}
static void storageDownload(){
 if(!setupAuthorized())return;
 if(!storageMounted){server.send(503,"text/plain","SD not mounted");return;}
 String path=server.arg("p");if(!sdPathValid(path)||path=="/"){server.send(400,"text/plain","Invalid SD file path");return;}
 File f=SD.open(path,FILE_READ);
 if(!f||f.isDirectory()){f.close();server.send(404,"text/plain","File not found");return;}
 if(f.size()>16UL*1024*1024){f.close();server.send(413,"text/plain","Download exceeds 16 MiB preview limit");return;}
 String name=path.substring(path.lastIndexOf('/')+1);
 server.sendHeader("Cache-Control","no-store");
 server.sendHeader("X-Content-Type-Options","nosniff");
 server.sendHeader("Content-Disposition","attachment; filename=\"download.bin\"; filename*=UTF-8''"+sdUrl(name));
 size_t expected=f.size();size_t sent=server.streamFile(f,"application/octet-stream");f.close();
 if(sent!=expected)Serial.println("SD_DOWNLOAD_INCOMPLETE");
}

static void loadSensorCorrections(){
 Preferences n;if(!n.begin("multipanel",true))return;
 mp_sensor::Corrections c;
 if(n.isKey("sensor_cal_v1")&&n.getBytesLength("sensor_cal_v1")==sizeof(c)&&n.getBytes("sensor_cal_v1",&c,sizeof(c))==sizeof(c)&&mp_sensor::valid(c))sensorCorrection=c;
 n.end();
}
static void saveSensorCorrections(){
 if(!setupAuthorized())return;
 if(rebootAt||server.arg("nonce")!=setupNonce){server.send(403,"text/plain","Forbidden");return;}
 String ts=server.arg("st"),hs=server.arg("sh");ts.replace(',','.');hs.replace(',','.');
 mp_sensor::Corrections c;
 if(!parseNumber(ts,c.temp)||!parseNumber(hs,c.humidity)||!mp_sensor::valid(c)){server.send(400,"text/plain",webTr("Invalid correction range","Nieprawidłowy zakres korekty"));return;}
 if(c.temp!=sensorCorrection.temp||c.humidity!=sensorCorrection.humidity){
  Preferences n;if(!n.begin("multipanel",false)){server.send(500,"text/plain","NVS unavailable");return;}
  mp_sensor::Corrections verify;
  bool ok=n.putBytes("sensor_cal_v1",&c,sizeof(c))==sizeof(c)&&n.getBytes("sensor_cal_v1",&verify,sizeof(verify))==sizeof(verify)&&verify.temp==c.temp&&verify.humidity==c.humidity;n.end();
  if(!ok){server.send(500,"text/plain","NVS verification failed");return;}
  sensorCorrection=c;localeRedraw=true;
 }
 server.sendHeader("Location","/#sensors");server.send(303,"text/plain","");
}
static void setupForm(){
 if(!setupAuthorized())return;
 String h="<!doctype html><html lang='"+String(globalLang()==UiLang::PL?"pl":"en")+"'><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>"+String(webTr("MultiPanel SETUP","MultiPanel USTAWIENIA"))+"</title><style>body{font:16px system-ui;max-width:680px;margin:24px auto;padding:12px}label{display:block;margin:12px 0}input:not([type=checkbox]),select{display:block;width:95%;padding:8px}button{padding:12px}fieldset{margin:16px 0}</style><h1>"+String(webTr("MultiPanel SETUP","MultiPanel USTAWIENIA"))+"</h1><p><a href='/aprs'>"+String(webTr("APRS diagnostics","Diagnostyka APRS"))+"</a> | <a href='/storage'>"+String(webTr("STORAGE","PAMIĘĆ"))+"</a> | <a href='/files'>"+String(webTr("SD card","Karta SD"))+"</a></p>";
 h+="<p><a href=\'/power\'>"+String(webTr("POWER statistics","ZASILANIE – statystyki"))+"</a></p>";
 h+="<p><a href='/rf'>RF</a> | <a href='/saver'>"+String(webTr("Screensaver","Wygaszacz"))+"</a></p>";
 h+="<form method=post action=/language><input type=hidden name=nonce value='"+setupNonce+"'><fieldset><legend>"+webTr("Language","Język")+"</legend><label>"+webTr("Global language","Język globalny")+langSelect("lg",localeConfig[0],false)+"</label>";
 const char* ids[]={"SYSTEM","METEO","NETWORK","APRS","SENSOR","HA","RADIO","POWER","GALLERY","READER"};
 const char* names[]={"System","Meteo","Sieć","APRS","Czujniki","HA","Radio","Zasilanie","Galeria","Czytnik"};
 for(unsigned i=0;i<mp_locale::Modules;i++)h+="<label>"+String(webTr(ids[i],names[i]))+langSelect("lm"+String(i),localeConfig[i+1],true)+"</label>";
 h+="<button>"+String(webTr("Save languages","Zapisz języki"))+"</button></fieldset></form>";
 h+="<form id=sensors method=post action=/sensor-calibration><input type=hidden name=nonce value='"+setupNonce+"'><fieldset><legend>"+String(webTr("SENSORS - SHT30 calibration","CZUJNIKI - kalibracja SHT30"))+"</legend>";
 h+="<label>"+String(webTr("Temperature correction (C)","Korekta temperatury (°C)"))+"<input type=number name=st min=-20 max=20 step=0.1 required value='"+String(sensorCorrection.temp,1)+"'></label>";
 h+="<label>"+String(webTr("Humidity correction (percentage points)","Korekta wilgotności (pkt proc.)"))+"<input type=number name=sh min=-50 max=50 step=0.1 required value='"+String(sensorCorrection.humidity,1)+"'></label>";
 if(sensorLocal.valid){auto v=mp_sensor::calculate(sensorLocal.temp,sensorLocal.humidity,sensorCorrection);h+="<p>"+String(webTr("Raw","Surowe"))+": "+String(sensorLocal.temp,1)+" C / "+String(sensorLocal.humidity,1)+"% &rarr; "+String(webTr("Corrected","Po korekcie"))+": "+String(v.temp,1)+" C / "+String(v.humidity,1)+"%</p>";}
 h+="<button>"+String(webTr("Save sensor corrections","Zapisz korekty czujników"))+"</button></fieldset></form>";
 h+="<form method=post action=/save><input type=hidden name=nonce value='"+setupNonce+"'><h2>"+webTr("Shared Wi-Fi","Wspólne Wi-Fi")+"</h2><label>SSID<input name=ssid maxlength=32 required value='"+esc(ssid)+"'></label><label>"+webTr("WPA password (leave blank to keep existing for same SSID)","Hasło WPA (puste zachowuje hasło tej samej sieci)")+"<input type=password name=pw maxlength=63 autocomplete=new-password></label>";
 h+="<h2>"+String(webTr("APRS / METEO shared location","APRS / METEO – wspólna lokalizacja"))+"</h2><label>"+webTr("APRS login (blank disables)","Znak APRS (puste wyłącza)")+"<input name=ac maxlength=15 value='"+esc(aprsCall)+"'></label><label>"+webTr("Latitude","Szerokość geograficzna")+"<input name=lat required value='"+String(aprsLat,6)+"'></label><label>"+webTr("Longitude","Długość geograficzna")+"<input name=lon required value='"+String(aprsLon,6)+"'></label><label>"+webTr("Radar radius km","Promień radaru km")+"<input type=number min=1 max=100 name=ar required value='"+String(aprsRadius,0)+"'></label>";
 for(int i=0;i<3;i++)h+="<label>"+String(webTr("Tracker ","Obserwowany znak "))+String(i+1)+"<input name=aw"+String(i)+" maxlength=15 value='"+esc(aprsWatch[i])+"'></label>";
 h+="<label><input type=checkbox name=aa value=1"+String(aprsAll?" checked":"")+"> "+webTr("All station types","Wszystkie typy stacji")+"</label><button>"+webTr("Save settings","Zapisz ustawienia")+"</button></form><p>"+webTr("Local setup only. No cloud upload. Configuration stored in device NVS.","Konfiguracja lokalna. Dane nie są wysyłane do chmury. Ustawienia zapisane w NVS.")+"</p>";
 server.sendHeader("Cache-Control","no-store");server.send(200,"text/html; charset=utf-8",h);
}
static void saveSetup(){
 if(!setupAuthorized())return;
 if(rebootAt||server.arg("nonce")!=setupNonce){server.send(403,"text/plain","Forbidden");return;}
 String ns=server.arg("ssid"),pw=server.arg("pw"),ac=server.arg("ac"),lat=server.arg("lat"),lon=server.arg("lon"),ar=server.arg("ar"),watch[3];
 ac.trim();ac.toUpperCase();for(int i=0;i<3;i++){watch[i]=server.arg("aw"+String(i));watch[i].trim();watch[i].toUpperCase();}
 if(!pw.length()&&ns==ssid)pw=password;
 float la,lo,rr;
 bool valid=ns.length()&&ns.length()<=32&&pw.length()>=8&&pw.length()<=63&&cleanField(ns)&&cleanField(pw)&&(!ac.length()||aprsValidCall(ac))&&parseNumber(lat,la)&&fabs(la)<=90&&parseNumber(lon,lo)&&fabs(lo)<=180&&parseNumber(ar,rr)&&rr>=1&&rr<=100&&floorf(rr)==rr;
 for(int i=0;i<3;i++)valid=valid&&(!watch[i].length()||aprsValidCall(watch[i]));
 for(int i=0;i<3;i++)for(int j=i+1;j<3;j++)if(watch[i].length()&&watch[i]==watch[j])valid=false;
 if(!valid){server.send(400,"text/plain","Invalid settings. Use WPA password 8-63 bytes, coordinates, unique tracker calls and integer radius 1-100.");return;}
 String record=ns+"\n"+pw+"\n"+ac+"\n"+String(la,6)+"\n"+String(lo,6)+"\n"+String(rr,0)+"\n"+(server.hasArg("aa")?"1":"0")+"\n"+watch[0]+"\n"+watch[1]+"\n"+watch[2];
 if(!prefs.begin("multipanel",false)){server.send(500,"text/plain","NVS unavailable");return;}
 bool ok=prefs.putString("setup_v1",record)==record.length()&&prefs.getString("setup_v1","")==record;prefs.end();
 if(!ok){server.send(500,"text/plain","NVS verification failed; not restarting");return;}
 if(setupAP||ns!=ssid||pw!=password){
   server.send(200,"text/plain",webTr("Saved. Reconnect to your normal Wi-Fi. MultiPanel will restart.","Zapisano. Po zmianie Wi-Fi urządzenie uruchomi się ponownie."));rebootAt=millis()+1500;return;
 }
 // On LAN, update only APRS configuration while the network and web server stay connected.
 if(!aprsConfigLock){server.send(503,"text/plain","APRS unavailable; restart required");return;}
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);
 bool changed=ac!=aprsCall||fabsf(la-aprsLat)>0.0000005f||fabsf(lo-aprsLon)>0.0000005f||rr!=aprsRadius||server.hasArg("aa")!=aprsAll;
 for(int i=0;i<3;i++)if(watch[i]!=aprsWatch[i])changed=true;
 if(changed){loadSetupRecord(record);aprsRefresh=true;aprsGeneration.fetch_add(1);aprsRevision.fetch_add(1);}
 xSemaphoreGive(aprsConfigLock);
 localeRedraw=true;
 server.sendHeader("Location","/");server.send(303,"text/plain","");
}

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
Rect setupRect(){return {44,420,210,36};}
Rect sdLifecycleRect(){return {700,420,210,36};}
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
static String panelClockShown;
static uint32_t panelClockLastPoll=0;
static void drawClockField(const String& label){
 auto& d=M5.Display;
 // Landscape: center 320px field, separate from title and network status.
 d.fillRect(W/2-160,12,320,48,TFT_BLACK);
 textAt(label,W/2-144,24,3,TFT_WHITE,TFT_BLACK);
 panelClockShown=label;
}
static void panelClockPoll(){
 uint32_t now=millis();
 if(now-panelClockLastPoll<1000UL)return;
 panelClockLastPoll=now;
 String label=panelClockLabel();
 if(label==panelClockShown)return;
 auto& d=M5.Display;
 d.startWrite();
 drawClockField(label);
 d.endWrite();
}
void drawHeader(){
  auto& d=M5.Display;
  d.fillRect(0,0,W,72,TFT_BLACK);
  textAt("MULTIPANEL",20,15,4,TFT_WHITE,TFT_BLACK);
  textAt("M5Paper | SP7UTO",22,49,2,TFT_WHITE,TFT_BLACK);
  drawClockField(panelClockLabel());
  textAt(connected?tr("Wi-Fi: ONLINE"):tr("Wi-Fi: OFFLINE"),W-280,14,2,TFT_WHITE,TFT_BLACK);
  textAt(String(tr("BAT "))+battery(),W-280,42,2,TFT_WHITE,TFT_BLACK);
}
void drawHome(){
  auto& d=M5.Display;
  for(unsigned i=0;i<8;i++){
    Rect r=tileRect(i);
    d.drawRoundRect(r.x,r.y,r.w,r.h,10,TFT_BLACK);
    d.drawRoundRect(r.x+1,r.y+1,r.w-2,r.h-2,9,TFT_BLACK);
    glyph(i,r.x+14,r.y+12);
    textAt(tr(tiles[i].title),r.x+14,r.y+66,strlen(tr(tiles[i].title))>10?2:3);
    textAt(tr(tiles[i].subtitle),r.x+14,r.y+97,2);
    String state=(i==0)?tr("READY"):(i==2)?(connected?tr("ONLINE"):tr("OFFLINE")) :(i==4)?tr("READY"):(i==7)?battery():(i==3)?(aprsOnline.load()?tr("LIVE"):tr("OFFLINE")):tr("PLANNED");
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

// Local FILES browser: bounded sorted windows, no SD access during EPD writes.
// Local mutations reuse the validated USB/WWW helpers.
static constexpr unsigned filesPage=9, filesRows=6, filesScanMax=512;
struct FilesEntry {String name;uint32_t bytes=0;bool folder=false;};
static FilesEntry filesEntries[filesRows+1],filesAnchor,filesSelected;
static String filesPath="/multipanel",filesStatus;
static unsigned filesCount=0,filesSort=0;
static unsigned filesTotalFiles=0,filesTotalDirs=0;
static uint64_t filesTotalBytes=0;
static bool filesStatsPartial=false;
static bool filesDirty=true,filesMounted=false,filesMore=false,filesPrev=false,filesDetail=false,filesLimited=false;
static int filesDirection=0;
static unsigned faMode=0,faOp=0; // 0 browse, 1 select, 2 menu, 3 keyboard, 4 confirm, 5 result
static bool faShift=false,faFolder=false;
static uint32_t faEpoch=0,faSize=0;
static String faSource,faInput,faDest,faResult;
static void faCancel(){faMode=0;faOp=0;faSource="";faInput="";faDest="";faResult="";}
static String filesExt(const String& name){
 int i=name.lastIndexOf('.');String ext=i<0?String(""):name.substring(i+1);ext.toUpperCase();return ext;
}
static String filesKind(const FilesEntry& e){
 if(e.folder)return "DIR";
 String ext=filesExt(e.name);
 if(ext=="TXT"||ext=="EPUB"||ext=="FB2"||ext=="MOBI"||ext=="PRC"||ext=="AZW3")return "BOOK";
 if(ext=="CBZ")return "COMIC";
 if(ext=="JPG"||ext=="JPEG"||ext=="PNG"||ext=="BMP"||ext=="QOI"||ext=="GIF"||ext=="WEBP")return "IMAGE";
 if(ext=="PDF"||ext=="HTML"||ext=="HTM"||ext=="MD"||ext=="CSV"||ext=="JSON")return "DOC";
 return "FILE";
}
static int filesCompare(const FilesEntry& a,const FilesEntry& b){
 if(a.folder!=b.folder)return a.folder?-1:1;
 if(filesSort==1&&!a.folder){
  int c=filesExt(a.name).compareTo(filesExt(b.name));if(c)return c;
 }
 if(filesSort==2&&!a.folder&&a.bytes!=b.bytes)return a.bytes<b.bytes?-1:1;
 String an=a.name,bn=b.name;an.toLowerCase();bn.toLowerCase();
 int c=an.compareTo(bn);return c?c:a.name.compareTo(b.name);
}
static void filesReset(){
 faCancel();filesDirection=0;filesDirty=true;filesDetail=false;filesPrev=false;filesMore=false;filesCount=0;
}
static void filesEnter(){filesPath="/multipanel";filesReset();}
static void filesPrepare(){
 if(filesMounted!=storageMounted){filesMounted=storageMounted;filesReset();}
 if(!filesDirty)return;
 filesDirty=false;filesCount=0;filesLimited=false;filesMore=false;filesPrev=false;filesStatus="";
 filesTotalFiles=0;filesTotalDirs=0;filesTotalBytes=0;filesStatsPartial=false;
 if(!storageMounted){filesStatus="SD not mounted";filesDetail=false;return;}
 File dir=SD.open(filesPath,FILE_READ);
 if(!dir||!dir.isDirectory()){
  dir.close();
  if(filesPath!="/"){filesPath="/";filesDirection=0;filesDetail=false;dir=SD.open("/",FILE_READ);}
  if(!dir||!dir.isDirectory()){dir.close();filesStatus="Directory unavailable";return;}
 }
 unsigned scanned=0,n=0;bool before=false,after=false;
 while(true){
  File f=dir.openNextFile();if(!f)break;
  if(scanned++>=filesScanMax){f.close();filesLimited=true;filesStatsPartial=true;break;}
  FilesEntry e;e.name=f.name();int slash=e.name.lastIndexOf('/');if(slash>=0)e.name=e.name.substring(slash+1);
  e.folder=f.isDirectory();e.bytes=f.size();
  // Count before filtering names or selecting the current sorted window.
  if(e.folder)filesTotalDirs++;else{filesTotalFiles++;filesTotalBytes+=uint64_t(f.size());}
  f.close();
  if(!sdPathValid(sdJoin(filesPath,e.name))){filesLimited=true;continue;}
  if(filesDirection){
   int c=filesCompare(e,filesAnchor);
   if(c<=0)before=true;if(c>=0)after=true;
   if((filesDirection>0&&c<=0)||(filesDirection<0&&c>=0))continue;
  }
  unsigned i=0;
  while(i<n&&(filesDirection<0?filesCompare(filesEntries[i],e)>0:filesCompare(filesEntries[i],e)<0))i++;
  if(i<=filesRows){
   unsigned end=min(n,filesRows);for(unsigned j=end;j>i;j--)filesEntries[j]=filesEntries[j-1];
   filesEntries[i]=e;if(n<filesRows+1)n++;
  }
  if(scanned%16==0)delay(1);
 }
 dir.close();
 filesCount=min(n,filesRows);
 if(filesDirection<0){
  for(unsigned i=0;i<filesCount/2;i++){FilesEntry e=filesEntries[i];filesEntries[i]=filesEntries[filesCount-1-i];filesEntries[filesCount-1-i]=e;}
  filesPrev=n>filesRows;filesMore=after;
 }else{filesPrev=filesDirection>0&&before;filesMore=n>filesRows;}
 if(!filesCount&&filesDirection){filesDirection=0;filesDirty=true;filesPrepare();}
}
static String filesShort(const String& input,unsigned limit){
 // Default EPD font has no verified Latin Extended coverage.
 // Replace each non-ASCII UTF-8 sequence with '?' for display only.
 String out;
 for(unsigned i=0;i<input.length();i++){
  unsigned char c=input[i];
  if((c&0xC0)==0x80)continue;
  if(out.length()>=limit){if(limit>=3)out=out.substring(0,limit-3)+"...";break;}
  out+=char(c>=32&&c<127?c:'?');
 }
 return out;
}
static Rect filesHomeButton(){return {20,H-46,160,36};}
static Rect filesUp(){return {24,118,140,34};}
static Rect filesSortButton(){return {180,118,240,34};}
static Rect filesBackPage(){return {616,118,148,34};}
static Rect filesNextPage(){return {780,118,148,34};}
static Rect filesRow(unsigned i){return {24,157+int(i)*48,904,43};}
static Rect filesDetailBack(){return {24,420,180,36};}
static String filesTotalLabel(){
 char exact[24];snprintf(exact,sizeof(exact),"%llu",(unsigned long long)filesTotalBytes);
 String result=String(exact)+" B";
 if(filesTotalBytes>=1073741824ULL)result+=" ("+String(double(filesTotalBytes)/1073741824.0,1)+" GiB)";
 else if(filesTotalBytes>=1048576ULL)result+=" ("+String(double(filesTotalBytes)/1048576.0,1)+" MiB)";
 else if(filesTotalBytes>=1024ULL)result+=" ("+String(double(filesTotalBytes)/1024.0,1)+" KiB)";
 return result;
}
// Only printable ASCII paths are mutable locally: confirmation must be
// unambiguous with the current display font. Other names remain browsable.
static bool faAscii(const String& p){for(unsigned i=0;i<p.length();i++)if(uint8_t(p[i])<32||uint8_t(p[i])>126)return false;return p.length()>0;}
static bool faAllowed(const String& p){
 if(!faAscii(p)||!p.startsWith("/multipanel/")||sdAdminProtected(p))return false;
 String lower=p;lower.toLowerCase();
 return lower!="/multipanel/books"&&lower!="/multipanel/images"&&lower!="/multipanel/documents";
}
static bool faCanCreate(){return storageMounted&&faAscii(filesPath)&&(filesPath=="/multipanel"||filesPath.startsWith("/multipanel/"))&&filesPath!="/multipanel/aprs"&&!filesPath.startsWith("/multipanel/aprs/");}
static Rect faNew(){return {430,118,82,34};}
static Rect faManage(){return {520,118,88,34};}
static Rect faMenuButton(int i){return {24+i*226,405,210,40};}
static Rect faKey(int i){return {24+(i%10)*91,218+(i/10)*46,82,38};}
static Rect faBottom(int i){return {24+i*182,421,170,38};}
static const char* faKeys(){return faShift?"1234567890QWERTYUIOPASDFGHJKL_ZXCVBNM-./":"1234567890qwertyuiopasdfghjkl_zxcvbnm-./";}
static void faWrapped(const String& p,int y){
 for(unsigned i=0;i<p.length();i+=72)textAt(p.substring(i,i+72),24,y+int(i/72)*19,2);
}
static void faBegin(unsigned op,const String& source,bool folder,uint32_t bytes){
 faOp=op;faSource=source;faFolder=folder;faSize=bytes;faEpoch=sdAdminEpoch;faShift=false;faDest="";
 if(op==1)faInput="";
 else if(op==2)faInput=source.substring(source.lastIndexOf('/')+1);
 else if(op==3)faInput=source;
 else{faInput="";faMode=4;return;}
 faMode=3;
}
static void faFinish(const char* error){
 faResult=error?String(error):String("OK");faMode=5;filesDirty=true;filesDirection=0;
 Serial.println("MP_FILES_ADMIN_RESULT="+faResult);
}
static void faConfirm(){
 if(!storageMounted||!storageVerified||rebootAt||usbPutActive||sdUploadSeen){faFinish("NOT_READY_OR_BUSY");return;}
 if(faEpoch!=sdAdminEpoch){faFinish("SD_CHANGED_RESELECT");return;}
 if(faOp!=1){
  if(!faAllowed(faSource)||!sdAdminCanonical(faSource)){faFinish("INVALID_PATH");return;}
  File f=SD.open(faSource,FILE_READ);bool ok=f&&f.isDirectory()==faFolder&&(faFolder||f.size()==faSize);f.close();
  if(!ok){faFinish("SOURCE_CHANGED");return;}
 }
 if(faOp!=4&&!faAllowed(faDest)){faFinish("PROTECTED_OR_INVALID");return;}
 const char* error=faOp==1?sdAdminMkdir(faDest):faOp==4?sdAdminRemove(faSource):sdAdminMove(faSource,faDest);
 faFinish(error);
}
static bool faScreen(){
 if(faMode<2)return false;
 textAt(tr("FILES ADMIN"),24,82,3);
 if(faMode==2){
  textAt(tr("SELECTED ITEM"),24,132,2);faWrapped(faSource,164);
  textAt(faFolder?"DIR":String(faSize)+" B",24,254,2);
  button(faMenuButton(0),tr("RENAME"));button(faMenuButton(1),tr("MOVE"));button(faMenuButton(2),tr("DELETE"));button(faMenuButton(3),tr("CANCEL"));return true;
 }
 if(faMode==3){
  textAt(faOp==1?tr("NEW DIRECTORY"):faOp==2?tr("NEW NAME"):tr("DESTINATION PATH"),24,126,2);
  faWrapped(faInput,142);
  for(int i=0;i<40;i++){char label[2]={faKeys()[i],0};button(faKey(i),label);}
  button(faBottom(0),tr("SHIFT"));button(faBottom(1),tr("SPACE"));button(faBottom(2),tr("BACKSPACE"));button(faBottom(3),tr("CLEAR"));button(faBottom(4),tr("NEXT"));return true;
 }
 if(faMode==4){
  textAt(faOp==1?tr("CREATE DIRECTORY?"):faOp==4?tr("PERMANENT DELETE?"):tr("CONFIRM MOVE / RENAME"),24,124,3);
  if(faOp!=1){textAt(tr("SOURCE"),24,170,2);faWrapped(faSource,194);}
  if(faOp!=4){textAt(tr("DESTINATION"),24,284,2);faWrapped(faDest,308);}
  if(faOp==4)textAt(tr("One file or empty directory only"),24,310,2);
  button(faMenuButton(0),tr("CANCEL"));button(faMenuButton(3),tr("CONFIRM"));return true;
 }
 textAt(tr("OPERATION RESULT"),24,145,3);textAt(faResult,24,210,2);button(faMenuButton(0),tr("BACK"));return true;
}
static bool faTouch(int x,int y){
 if(faMode<2)return false;
 if(faMode==2){
  for(int i=0;i<4;i++)if(faMenuButton(i).contains(x,y)){if(i==3)faCancel();else faBegin(i+2,faSource,faFolder,faSize);return true;}
 }else if(faMode==3){
  for(int i=0;i<40;i++)if(faKey(i).contains(x,y)){
   char c=faKeys()[i];if((faOp==3||c!='/')&&faInput.length()<(faOp==3?240:120))faInput+=c;return true;
  }
  for(int i=0;i<5;i++)if(faBottom(i).contains(x,y)){
   if(i==0)faShift=!faShift;
   else if(i==1){if(faInput.length()<(faOp==3?240:120))faInput+=' ';}
   else if(i==2){if(faInput.length())faInput.remove(faInput.length()-1);}
   else if(i==3)faInput="";
   else{
    faDest=faOp==1?sdJoin(filesPath,faInput):faOp==2?sdJoin(sdParent(faSource),faInput):faInput;
    if(!faInput.length()||(faOp!=3&&faInput.indexOf('/')>=0)||!faAllowed(faDest)||!sdAdminNewPath(faDest)){faFinish("INVALID_DESTINATION");return true;}
    faMode=4;
   }
   return true;
  }
 }else if(faMode==4){
  if(faMenuButton(0).contains(x,y)){faCancel();return true;}
  if(faMenuButton(3).contains(x,y)){faConfirm();return true;}
 }else if(faMenuButton(0).contains(x,y)){filesReset();return true;}
 return false;
}

// Gallery is read-only. Decode from bounded PSRAM input to a RAM sprite
// before acquiring the display transaction; SD and EPD share SPI.
static constexpr unsigned galleryPage=10;
static constexpr int galleryW=912,galleryH=332;
static constexpr size_t galleryMaxBytes=2*1024*1024;
static M5Canvas galleryCanvas(&M5.Display),galleryFrame(&M5.Display);
static bool galleryFull=false,galleryViewDirty=true,galleryFrameReady=false;
static unsigned galleryTurn=0,galleryZoom=0;
static float galleryPanX=0,galleryPanY=0;
static const float galleryZooms[]={1.0f,1.5f,2.0f,3.0f,4.0f};
static String galleryPath,galleryStatus;
static String saverRecord="L",saverMessage;
static bool saverNetwork=false;
static bool saverValid(const String& record){
 return record=="L"||record=="B"||(record.startsWith("C/")&&record.length()<=241&&sdPathValid(record.substring(1)));
}
static bool saverStore(const String& record){
 if(!saverValid(record)||usbPutActive||sdUploadSeen||rebootAt||setupActive)return false;
 Preferences n;if(!n.begin("multipanel",false))return false;
 bool ok=n.putString("saver_v1",record)==record.length()&&n.getString("saver_v1","")==record;
 n.end();if(ok)saverRecord=record;return ok;
}
static void saverLoad(){
 Preferences n;if(!n.begin("multipanel",true))return;
 String record=n.getString("saver_v1","L");n.end();if(saverValid(record))saverRecord=record;
}
static Rect gallerySaverButton(){return {440,78,198,28};}
static Rect saverPanelButton(){return {24,140,230,38};}
static Rect saverModeButton(unsigned i){return {24+int(i)*300,245,280,42};}
static bool saverPreview=false;
static bool pocketRehearsal=false,pocketWaitDisplay=false,pocketIgnoreB=false;
static uint32_t pocketWaitAt=0;
static mp_pocket::Rehearsal pocketTrial;
static mp_resume::State pocketTrialState;
static Rect pocketPanelTestButton(){return {W-260,140,220,38};}
static uint32_t saverPreviewAt=0;
static bool showSaverPreview(bool fromReader);
static Rect readerSaverPreviewButton(){return {W-190,H-98,170,36};}
static Rect readerPocketTestButton(){return {W/3,H-98,min(180,W/3-20),36};}

static uint32_t galleryWidth=0,galleryHeight=0,galleryBytes=0;
static bool galleryReady=false,galleryDirty=false;
static uint32_t galleryEpoch=0;
static unsigned galleryFormat(const String& path){
 int dot=path.lastIndexOf('.');String ext=dot<0?"":path.substring(dot+1);ext.toUpperCase();
 if(ext=="JPG"||ext=="JPEG")return 1;
 if(ext=="PNG")return 2;
 if(ext=="BMP")return 3;
 if(ext=="QOI")return 4;
 return 0;
}
static uint32_t galleryBE32(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
static uint32_t galleryLE32(const uint8_t* p){return uint32_t(p[3])<<24|uint32_t(p[2])<<16|uint32_t(p[1])<<8|p[0];}
static bool galleryDimensions(const uint8_t* p,size_t n,unsigned kind,uint32_t& width,uint32_t& height){
 width=height=0;
 if(kind==1){
  if(n<4||p[0]!=0xff||p[1]!=0xd8)return false;
  size_t at=2;
  while(at+3<n){
   if(p[at++]!=0xff)return false;
   while(at<n&&p[at]==0xff)at++;
   if(at>=n)return false;
   unsigned mark=p[at++];
   if(mark==0xd9||mark==0xda)return false;
   if(mark==0x01||(mark>=0xd0&&mark<=0xd7))continue;
   if(at+2>n)return false;
   size_t size=(size_t(p[at])<<8)|p[at+1];
   if(size<2||size>n-at)return false;
   // Baseline JPEG only; progressive is intentionally not accepted.
   if(mark==0xc0){
    if(size<8||p[at+2]!=8)return false;
    height=uint32_t(p[at+3])<<8|p[at+4];width=uint32_t(p[at+5])<<8|p[at+6];break;
   }
   if(mark==0xc1||mark==0xc2||mark==0xc3||mark==0xc5||mark==0xc6||mark==0xc7||mark==0xc9||mark==0xca||mark==0xcb||mark==0xcd||mark==0xce||mark==0xcf)return false;
   at+=size;
  }
 }else if(kind==2){
  const uint8_t sig[]={137,80,78,71,13,10,26,10};
  if(n<33||memcmp(p,sig,8)||galleryBE32(p+8)!=13||memcmp(p+12,"IHDR",4))return false;
  width=galleryBE32(p+16);height=galleryBE32(p+20);
  if(p[24]>8||p[26]||p[27]||p[28])return false; // noninterlaced <=8-bit samples
 }else if(kind==3){
  if(n<54||p[0]!='B'||p[1]!='M'||galleryLE32(p+14)<40||galleryLE32(p+30)!=0)return false;
  width=galleryLE32(p+18);uint32_t raw=galleryLE32(p+22);height=(raw&0x80000000UL)?0UL-raw:raw;
  unsigned bpp=unsigned(p[28])|(unsigned(p[29])<<8);
  if(p[26]!=1||p[27]!=0||(bpp!=24&&bpp!=32&&bpp!=8&&bpp!=4&&bpp!=1))return false;
  uint64_t row=((uint64_t(width)*bpp+31)/32)*4,off=galleryLE32(p+10);
  if(width>2048||height>2048||off<54||off>n||row*height>n-off)return false;
 }else if(kind==4){
  if(n<22||memcmp(p,"qoif",4)||(p[12]!=3&&p[12]!=4)||p[13]>1)return false;
  width=galleryBE32(p+4);height=galleryBE32(p+8);
  const uint8_t end[]={0,0,0,0,0,0,0,1};if(memcmp(p+n-8,end,8))return false;
 }else return false;
 return width&&height&&width<=2048&&height<=2048&&uint64_t(width)*height<=2097152ULL;
}
static void galleryRelease(){
 galleryFrame.deleteSprite();galleryCanvas.deleteSprite();galleryReady=false;galleryFrameReady=false;galleryViewDirty=true;
}
static void galleryOpen(const String& path){
 galleryRelease();galleryPath=path;galleryDirty=true;galleryStatus="";galleryEpoch=sdAdminEpoch;galleryFull=false;galleryTurn=galleryZoom=0;galleryPanX=galleryPanY=0;page=galleryPage;
}
static void galleryPrepare(){
 if(!storageMounted||galleryEpoch!=sdAdminEpoch){galleryRelease();galleryDirty=false;galleryStatus="SD changed - reopen image";return;}
 if(!galleryDirty)return;
 galleryDirty=false;galleryRelease();galleryWidth=galleryHeight=galleryBytes=0;
 unsigned kind=galleryFormat(galleryPath);
 if(!kind||!sdPathValid(galleryPath)){galleryStatus="Unsupported image";return;}
 File f=SD.open(galleryPath,FILE_READ);
 if(!f||f.isDirectory()){f.close();galleryStatus="Image unavailable";return;}
 size_t size=f.size();
 if(!size||size>galleryMaxBytes){f.close();galleryStatus="Image size limit";return;}
 uint8_t* data=static_cast<uint8_t*>(heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(!data){f.close();galleryStatus="PSRAM unavailable";return;}
 size_t read=0;
 while(read<size){size_t want=min(size-read,size_t(4096));size_t got=f.read(data+read,want);if(got!=want)break;read+=got;delay(1);}
 f.close();
 galleryBytes=size;
 if(read!=size||!galleryDimensions(data,size,kind,galleryWidth,galleryHeight)){free(data);galleryStatus="Invalid or unsupported image";return;}
 // Source at native resolution: max 4 MiB; compressed input max 2 MiB.
 galleryCanvas.setColorDepth(16);galleryCanvas.setPsram(true);
 if(!galleryCanvas.createSprite(galleryWidth,galleryHeight)){free(data);galleryStatus="Image buffer unavailable";return;}
 galleryCanvas.fillSprite(TFT_WHITE);
 int iw=galleryWidth,ih=galleryHeight;
 bool ok=false;
 if(kind==1)ok=galleryCanvas.drawJpg(data,size,0,0,iw,ih,0,0,1.0f,1.0f);
 else if(kind==2)ok=galleryCanvas.drawPng(data,size,0,0,iw,ih,0,0,1.0f,1.0f);
 else if(kind==3)ok=galleryCanvas.drawBmp(data,size,0,0,iw,ih,0,0,1.0f,1.0f);
 else if(kind==4)ok=galleryCanvas.drawQoi(data,size,0,0,iw,ih,0,0,1.0f,1.0f);
 free(data);
 if(!ok){galleryRelease();galleryStatus="Decode failed";return;}
 galleryCanvas.setPivot(float(galleryWidth)/2.0f,float(galleryHeight)/2.0f);
 galleryReady=true;galleryViewDirty=true;galleryStatus="OK";
 Serial.printf("MP_GALLERY_RESULT=OK,%lu,%lu,%lu\n",(unsigned long)galleryWidth,(unsigned long)galleryHeight,(unsigned long)galleryBytes);
}
static Rect galleryHomeButton(){return {190,H-46,155,36};}
static Rect galleryOpenButton(){return {470,420,210,36};}
static Rect galleryControl(unsigned i){return {24+int(i)*114,440,108,36};}
static Rect galleryPanButton(unsigned i){return {648+int(i)*70,78,64,28};}
static void galleryFit(){galleryZoom=0;galleryPanX=galleryPanY=0;galleryViewDirty=true;}
static void galleryViewport(){
 if(!galleryReady||!galleryViewDirty)return;
 galleryViewDirty=false;galleryFrameReady=false;
 int vw=galleryFull?W:galleryW,vh=galleryFull?H:galleryH;
 if(galleryFrame.width()!=vw||galleryFrame.height()!=vh||!galleryFrame.getBuffer()){
  galleryFrame.deleteSprite();galleryFrame.setColorDepth(16);galleryFrame.setPsram(true);
  if(!galleryFrame.createSprite(vw,vh)){galleryStatus="Image buffer unavailable";galleryFull=false;return;}
 }
 float rw=(galleryTurn&1)?galleryHeight:galleryWidth,rh=(galleryTurn&1)?galleryWidth:galleryHeight;
 float scale=min(float(vw)/rw,float(vh)/rh)*galleryZooms[galleryZoom];
 float maxX=max(0.0f,(rw*scale-vw)/2.0f),maxY=max(0.0f,(rh*scale-vh)/2.0f);
 galleryPanX=constrain(galleryPanX,-maxX,maxX);galleryPanY=constrain(galleryPanY,-maxY,maxY);
 galleryFrame.fillSprite(TFT_WHITE);
 galleryCanvas.pushRotateZoom(&galleryFrame,float(vw)/2+galleryPanX,float(vh)/2+galleryPanY,90.0f*galleryTurn,scale,scale);
 galleryFrameReady=true;galleryStatus="OK";
}
static int galleryNameCompare(const String& a,const String& b){
 String al=a,bl=b;al.toLowerCase();bl.toLowerCase();
 int c=al.compareTo(bl);return c?c:a.compareTo(b);
}
// Bounded single directory scan, no recursive search. Never touch unsupported
// suffixes. Refuse incomplete scans instead of silently omitting entries.
static bool galleryAdjacent(int direction){
 if(!storageMounted||!storageVerified||usbPutActive||sdUploadSeen||rebootAt)return false;
 String parent=sdParent(galleryPath),current=galleryPath.substring(galleryPath.lastIndexOf('/')+1);
 File dir=SD.open(parent,FILE_READ);if(!dir||!dir.isDirectory()){dir.close();return false;}
 String candidate,edge;unsigned scanned=0;bool limited=false;
 while(true){
  File f=dir.openNextFile();if(!f)break;
  if(scanned++>=filesScanMax){f.close();limited=true;break;}
  String name=f.name();int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);
  bool supported=!f.isDirectory()&&galleryFormat(name)&&sdPathValid(sdJoin(parent,name));f.close();
  if(supported&&name!=current){
   int c=galleryNameCompare(name,current);
   if(!edge.length()||direction*galleryNameCompare(name,edge)<0)edge=name;
   if(direction*c>0&&(!candidate.length()||direction*galleryNameCompare(name,candidate)<0))candidate=name;
  }
  if(scanned%16==0)delay(1);
 }
 dir.close();
 if(limited){galleryStatus="SCAN LIMITED: 512 entries / invalid names";return false;}
 if(!candidate.length())candidate=edge;
 if(!candidate.length())return false;
 bool full=galleryFull;galleryOpen(sdJoin(parent,candidate));galleryFull=full;return true;
}
static void galleryToggleFull(){if(galleryFrameReady){galleryFull=!galleryFull;galleryPanX=galleryPanY=0;galleryViewDirty=true;}}
static void galleryBackToFiles(){
 // Return to the current image's directory, not a stale prior file detail.
 filesPath=sdParent(galleryPath);filesReset();galleryFull=false;page=filesPage;
}
static bool galleryTouch(int x,int y){
 if(!galleryFull&&galleryReady&&gallerySaverButton().contains(x,y)){
  bool ok=storageMounted&&storageVerified&&galleryEpoch==sdAdminEpoch&&saverStore("C"+galleryPath);
  saverMessage=ok?"OK":"ERROR";return true;
 }
 if(galleryFull){galleryFull=false;galleryViewDirty=true;return true;}
 for(unsigned i=0;i<8;i++)if(galleryControl(i).contains(x,y)){
  if(i==0)galleryBackToFiles();
  else if(i==1||i==2)galleryAdjacent(i==1?-1:1);
  else if(galleryReady){
   if(i==3){galleryTurn=(galleryTurn+1)%4;galleryPanX=galleryPanY=0;galleryViewDirty=true;}
   else if(i==4&&galleryZoom){galleryZoom--;galleryViewDirty=true;}
   else if(i==5&&galleryZoom<4){galleryZoom++;galleryViewDirty=true;}
   else if(i==6)galleryFit();
   else if(i==7)galleryToggleFull();
  }
  return true;
 }
 if(galleryReady&&galleryZoom){
  for(unsigned i=0;i<4;i++)if(galleryPanButton(i).contains(x,y)){
   if(i==0)galleryPanX+=galleryW/4.0f;
   if(i==1)galleryPanX-=galleryW/4.0f;
   if(i==2)galleryPanY+=galleryH/4.0f;
   if(i==3)galleryPanY-=galleryH/4.0f;
   galleryViewDirty=true;return true;
  }
  if(Rect{24,108,galleryW,galleryH}.contains(x,y)){
   galleryPanX+=(galleryW/2.0f-(x-24));galleryPanY+=(galleryH/2.0f-(y-108));galleryViewDirty=true;return true;
  }
 }
 return false;
}
static void readerTocLabel(const char* label,int x,int y,int width,int height,bool small=false,uint16_t color=TFT_BLACK);
static void viewText(const char* key,int x,int y,int width,int height,bool small=false){readerTocLabel(viewTr(key),x,y,width,height,small);}
static void readerButtonLabel(const char* label,Rect r);
static void viewButton(Rect r,const char* label){M5.Display.fillRoundRect(r.x,r.y,r.w,r.h,7,TFT_BLACK);readerButtonLabel(viewTr(label),r);}
static void galleryScreen(){
 viewText("GALLERY",24,78,150,28);
 readerTocLabel(galleryPath.c_str(),180,78,250,23,true);
 if(galleryReady)button(gallerySaverButton(),saverMessage=="ERROR"?"SAVE ERROR":saverRecord=="C"+galleryPath?(uiLang==UiLang::PL?"WYBRANY":"SELECTED"):(uiLang==UiLang::PL?"WYGASZACZ":"SET SAVER"));
 if(galleryWidth&&galleryHeight)textAt(String(galleryWidth)+" x "+String(galleryHeight)+" | "+String(galleryBytes)+" B | "+String(galleryTurn*90)+" deg | "+String(galleryZooms[galleryZoom],1)+"x FIT",180,96,1);
 if(galleryFrameReady)galleryFrame.pushSprite(24,108);
 else viewText(galleryStatus.c_str(),24,184,W-48,32);
 if(galleryFrameReady&&galleryStatus!="OK")viewText(galleryStatus.c_str(),24,412,W-48,24,true);
 const char* labels[]={"BACK","PREV","NEXT","90 deg","-","+","FIT","FULL"};
 for(unsigned i=0;i<8;i++)if(i<3||galleryReady)viewButton(galleryControl(i),labels[i]);
 if(galleryReady&&galleryZoom){const char* arrows[]={"<",">","^","v"};for(unsigned i=0;i<4;i++)button(galleryPanButton(i),arrows[i]);}
}

// Read-only UTF-8 TXT reader. All SD/NVS I/O and layout before display transaction.
static constexpr unsigned readerPage=11;
static constexpr uint32_t readerMax=2*1024*1024;
static const uint8_t readerSizes[]={16,20,24,28,32,36,40};
static const uint8_t readerLeads[]={100,120,140,160,200};
static const uint8_t readerMargins[]={8,16,24,32,40,48,56,64};
struct ReaderPrefs {
 uint8_t version=1,family=0,size=2,leading=2,margin=2,justify=0,automatic=0,minutes=0,indicator=0,reset=1;
 uint16_t interval=30;
};
static ReaderPrefs readerPrefs;
static bool readerPrefsLoaded=false,readerPrefsDirty=false;
static bool readerPortrait=false,readerPortraitDirty=false;
static constexpr unsigned readerFamilyCount=sizeof(readerFamilyNames)/sizeof(readerFamilyNames[0]);
static bool readerFull=false,readerSettings=false,readerReady=false,readerDirty=false,readerLayoutDirty=true,readerFrameReady=false;
static bool readerPositionDirty=false;
static uint32_t readerEpoch=0,readerLength=0,readerStart=0,readerEnd=0,readerFirst=0,readerLastSave=0,readerChangedAt=0;
static uint32_t readerHistory[128];static unsigned readerHistoryCount=0;
static uint8_t* readerData=nullptr;
static mp_epub::Navigation* readerNavigation=nullptr;
static unsigned readerNavMode=0,readerTocStart=0; // 1 GO TO, 2 TOC, 3 percent, 4 position
static uint32_t readerJumpBack[32];static unsigned readerJumpCount=0;
static String readerDigits;
static mp_reader_tools::Marks readerMarks;
static mp_reader_tools::Results readerHits;
static bool readerMarksWritable=false,readerSearched=false;
static unsigned readerListStart=0,readerDeleteIndex=0;
static uint32_t readerSearchOrigin=0;
static String readerQuery,readerToolStatus;
static bool readerFullProgress=false,readerProgressDirty=false;
static uint8_t readerProgressMode=0; // 0 book+chapter, 1 book, 2 position, 3 off
static uint8_t readerIdentity[32];
static String readerPath,readerStatus,readerKey;
static M5Canvas readerFrame(&M5.Display);
static int readerShownSeconds=-1;
static mp_reader_auto::Timer readerAuto;
static bool readerIsTxt(const String& name){return filesExt(name)=="TXT";}
static bool readerIsEpub(const String& name){return filesExt(name)=="EPUB";}
static bool readerSupported(const String& name){return readerIsTxt(name)||readerIsEpub(name);}
static bool epubFileRead(void* ctx,uint32_t off,void* dest,size_t size){
 File& f=*static_cast<File*>(ctx);
 if(!f.seek(off))return false;
 size_t done=0;while(done<size){size_t chunk=min(size-done,size_t(4096));if(f.read(static_cast<uint8_t*>(dest)+done,chunk)!=chunk)return false;done+=chunk;delay(1);}return true;
}
static void* epubAlloc(size_t n){return heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
static bool epubInflate(const uint8_t* in,size_t packed,uint8_t* out,size_t plain){
 // The convenience ROM wrapper can place an ~11 KiB tinfl state on
 // the Arduino loop stack. Allocate explicitly in PSRAM instead.
 auto* state=static_cast<tinfl_decompressor*>(epubAlloc(sizeof(tinfl_decompressor)));
 if(!state){Serial.println("MP_EPUB_INFLATE_ALLOC_ERROR");return false;}
 memset(state,0,sizeof(*state));tinfl_init(state);
 size_t consumed=packed,produced=plain;
 Serial.printf("MP_EPUB_INFLATE_BEGIN=%lu,%lu,STATE=%lu,STACK=%lu\n",(unsigned long)packed,(unsigned long)plain,(unsigned long)sizeof(*state),(unsigned long)uxTaskGetStackHighWaterMark(nullptr));
 Serial.flush();
 tinfl_status status=tinfl_decompress(state,in,&consumed,out,out,&produced,TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
 free(state);
 bool ok=status==TINFL_STATUS_DONE&&produced==plain&&consumed==packed;
 Serial.printf("MP_EPUB_INFLATE_END=%d,STATUS=%d,IN=%lu,OUT=%lu\n",ok?1:0,int(status),(unsigned long)consumed,(unsigned long)produced);
 return ok;
}
static uint32_t epubCRC(const uint8_t* p,size_t n){return uint32_t(mz_crc32(0,p,n));}
static void epubYield(){delay(1);}

static bool readerPrefsValid(const ReaderPrefs& p){
 return p.version==1&&p.family<readerFamilyCount&&p.size<7&&p.leading<5&&p.margin<8&&p.justify<2&&p.automatic<2&&p.minutes<2&&p.indicator<2&&p.reset<2&&p.interval>=(p.minutes?1:5)&&p.interval<=(p.minutes?60:600);
}
static void readerLoadPrefs(){
 if(readerPrefsLoaded)return;readerPrefsLoaded=true;
 Preferences n;if(!n.begin("mp_reader",true))return;
 ReaderPrefs p;if(n.getBytesLength("settings")==sizeof(p)&&n.getBytes("settings",&p,sizeof(p))==sizeof(p)&&readerPrefsValid(p))readerPrefs=p;
 readerPortrait=n.getUChar("portrait",0)==1;
 readerFullProgress=n.getUChar("fullprogress",0)==1;readerProgressMode=n.getUChar("progressmode",0);if(readerProgressMode>3)readerProgressMode=0;
 n.end();
}
static void readerSavePrefs(){
 if(!readerPrefsDirty&&!readerPortraitDirty&&!readerProgressDirty)return;
 Preferences n;if(!n.begin("mp_reader",false))return;
 if(readerPrefsDirty){if(n.putBytes("settings",&readerPrefs,sizeof(readerPrefs))==sizeof(readerPrefs))readerPrefsDirty=false;else Serial.println("MP_READER_SETTINGS_SAVE_ERROR");}
 if(readerPortraitDirty){if(n.putUChar("portrait",readerPortrait?1:0)==1)readerPortraitDirty=false;else Serial.println("MP_READER_ORIENTATION_SAVE_ERROR");}
 if(readerProgressDirty){bool ok=n.putUChar("fullprogress",readerFullProgress?1:0)==1;ok=(n.putUChar("progressmode",readerProgressMode)==1)&&ok;if(ok)readerProgressDirty=false;}
 n.end();
}
struct ReaderPosition {uint8_t identity[32];uint32_t offset;};
static void readerSavePosition(){
 if(!readerReady||!readerPositionDirty||!readerKey.length())return;
 Preferences n;if(!n.begin("mp_reader",false))return;
 ReaderPosition p;memcpy(p.identity,readerIdentity,32);p.offset=readerStart;
 bool ok=n.putBytes(readerKey.c_str(),&p,sizeof(p))==sizeof(p);n.end();
 if(ok){readerPositionDirty=false;readerLastSave=millis();}else Serial.println("MP_READER_POSITION_SAVE_ERROR");
}
static void readerRelease(){
 readerSavePosition();readerSavePrefs();readerFrame.deleteSprite();if(readerData)free(readerData);readerData=nullptr;
 if(readerNavigation)free(readerNavigation);readerNavigation=nullptr;readerNavMode=readerTocStart=readerJumpCount=0;readerDigits="";
 readerMarks.count=0;readerMarksWritable=false;readerHits.count=0;readerHits.more=false;readerSearched=false;readerQuery="";readerToolStatus="";readerListStart=0;
 readerReady=readerFrameReady=false;readerLayoutDirty=true;readerFull=readerSettings=false;readerAuto.reset();
}
static uint32_t readerDecode(uint32_t& at,uint32_t end){
 if(at>=end)return 0;
 uint8_t c=readerData[at++];if(c<128)return c;
 unsigned count;uint32_t cp,mincp;
 if(c>=0xc2&&c<=0xdf){count=1;cp=c&31;mincp=128;}
 else if(c>=0xe0&&c<=0xef){count=2;cp=c&15;mincp=2048;}
 else if(c>=0xf0&&c<=0xf4){count=3;cp=c&7;mincp=65536;}
 else return 0xffffffff;
 if(count>end-at)return 0xffffffff;
 while(count--){uint8_t b=readerData[at++];if((b&0xc0)!=0x80)return 0xffffffff;cp=(cp<<6)|(b&63);}
 if(cp<mincp||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return 0xffffffff;return cp;
}
static bool readerBoundary(uint32_t p){return p>=readerFirst&&p<readerLength&&(readerData[p]&0xc0)!=0x80;}

static void readerLoadMarks(){
 mp_reader_tools::init(readerMarks,readerIdentity);readerMarksWritable=true;
 Preferences n;if(!n.begin("mp_marks",true))return;
 if(n.isKey(readerKey.c_str())){
  mp_reader_tools::Marks m;
  if(n.getBytesLength(readerKey.c_str())!=sizeof(m)||n.getBytes(readerKey.c_str(),&m,sizeof(m))!=sizeof(m)||
     !mp_reader_tools::valid(m,readerIdentity,readerBoundary)){
   readerMarksWritable=false;readerToolStatus="MARK DATA INVALID";Serial.println("MP_READER_MARK_LOAD_ERROR");
  }else readerMarks=m;
 }
 n.end();
}
static bool readerStoreMarks(const mp_reader_tools::Marks& candidate){
 if(!readerMarksWritable)return false;
 Preferences n;if(!n.begin("mp_marks",false)){readerToolStatus="SAVE ERROR";return false;}
 // Prevent overwriting a different/corrupt record, including hash-key collision.
 bool ok=true;
 if(n.isKey(readerKey.c_str())){
  mp_reader_tools::Marks old;
  ok=n.getBytesLength(readerKey.c_str())==sizeof(old)&&n.getBytes(readerKey.c_str(),&old,sizeof(old))==sizeof(old)&&!memcmp(&old,&readerMarks,sizeof(old));
 }
 if(ok)ok=n.putBytes(readerKey.c_str(),&candidate,sizeof(candidate))==sizeof(candidate);
 mp_reader_tools::Marks verify;
 if(ok)ok=n.getBytesLength(readerKey.c_str())==sizeof(verify)&&n.getBytes(readerKey.c_str(),&verify,sizeof(verify))==sizeof(verify)&&!memcmp(&candidate,&verify,sizeof(verify));
 n.end();
 if(!ok){readerMarksWritable=false;readerToolStatus="SAVE ERROR - REOPEN";Serial.println("MP_READER_MARK_SAVE_ERROR");return false;}
 readerMarks=candidate;return true;
}

static void readerRestore(){
 readerStart=readerFirst;Preferences n;
 if(!n.begin("mp_reader",true))return;
 ReaderPosition p;
 if(n.getBytesLength(readerKey.c_str())==sizeof(p)&&n.getBytes(readerKey.c_str(),&p,sizeof(p))==sizeof(p)&&!memcmp(p.identity,readerIdentity,32)&&readerBoundary(p.offset))readerStart=p.offset;
 n.end();
}
static void readerOpen(const String& path){
 readerRelease();readerLoadPrefs();readerPath=path;readerEpoch=sdAdminEpoch;readerDirty=true;readerStatus="";readerHistoryCount=0;readerStart=readerEnd=0;readerAuto.reset();readerPositionDirty=false;page=readerPage;
}
static void readerPrepare(){
 if(!storageMounted||readerEpoch!=sdAdminEpoch){readerRelease();readerDirty=false;readerStatus="SD changed - reopen book";return;}
 if(!readerDirty)return;readerDirty=false;
 File f=SD.open(readerPath,FILE_READ);
 if(!readerSupported(readerPath)||!sdPathValid(readerPath)||!f||f.isDirectory()){f.close();readerStatus="Book unavailable";return;}
 size_t n=f.size();uint32_t got=0;
 if(readerIsEpub(readerPath)){
  if(!n||n>mp_epub::ArchiveMax){f.close();readerStatus="EPUB archive limit";return;}
  const mp_epub::IO io{&f,epubFileRead,epubAlloc,free,epubInflate,epubCRC,epubYield};
  Serial.printf("MP_EPUB_BEGIN=%lu,PSRAM_FREE=%lu,STACK=%lu\n",(unsigned long)n,(unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),(unsigned long)uxTaskGetStackHighWaterMark(nullptr));Serial.flush();
  auto result=mp_epub::read(io,n);f.close();
  Serial.printf("MP_EPUB_PARSE_END=%d\n",result.data?1:0);
  if(!result.data){readerStatus=result.error;Serial.println("MP_EPUB_ERROR="+readerStatus);return;}
  readerData=result.data;readerNavigation=result.navigation;n=got=result.length;Serial.printf("MP_EPUB_OPEN=OK,%u,%lu\n",result.chapters,(unsigned long)n);
 }else{
  if(!n||n>readerMax){f.close();readerStatus="TXT size limit";return;}
  readerData=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!readerData){f.close();readerStatus="PSRAM unavailable";return;}
  while(got<n){size_t count=min(size_t(n-got),size_t(4096));if(f.read(readerData+got,count)!=count)break;got+=count;delay(1);}f.close();
 }
 readerLength=n;readerFirst=0;
 if(n>=3&&readerData[0]==0xef&&readerData[1]==0xbb&&readerData[2]==0xbf)readerFirst=3;
 bool valid=got==n&&readerFirst<n;
 if(valid)for(uint32_t at=readerFirst;at<n;){uint32_t cp=readerDecode(at,n);if(cp==0xffffffff||cp==0||(cp<32&&cp!=9&&cp!=10&&cp!=13)){valid=false;break;}if((at&4095)==0)delay(1);}
 if(!valid){readerRelease();readerStatus=readerIsEpub(readerPath)?"EPUB invalid UTF-8":"Invalid UTF-8 TXT";return;}
 // Full normalized text + exact path identity; TXT byte identity unchanged.
 mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
 int result=mbedtls_sha256_starts_ret(&ctx,0);
 if(!result)result=mbedtls_sha256_update_ret(&ctx,(const unsigned char*)readerPath.c_str(),readerPath.length()+1);
 if(!result)result=mbedtls_sha256_update_ret(&ctx,readerData,n);
 if(!result)result=mbedtls_sha256_finish_ret(&ctx,readerIdentity);
 mbedtls_sha256_free(&ctx);
 if(result){readerRelease();readerStatus="Book identity failed";return;}
 char key[16];key[0]='b';const char* hex="0123456789abcdef";for(int i=0;i<7;i++){key[1+i*2]=hex[readerIdentity[i]>>4];key[2+i*2]=hex[readerIdentity[i]&15];}key[15]=0;readerKey=key;
 readerRestore();readerLoadMarks();readerReady=true;readerLayoutDirty=true;readerLastSave=millis();readerStatus="OK";
 Serial.printf("MP_READER_OPEN=OK,%lu,%lu\n",(unsigned long)readerLength,(unsigned long)readerStart);
}
// Explicit test checkpoint; never read automatically during boot and never
// arm the real pocket lock or touch hardware power controls.
void draw();
static bool pocketTestIdle(){
 return !setupActive&&!rebootAt&&!usbPutActive&&!sdUploadSeen&&!saverPreview&&
  (page==0||page==3||page==readerPage);
}
static bool pocketFlushReader(){
 if(readerData||readerReady){
  readerSavePosition();readerSavePrefs();
  if(readerPositionDirty||readerPrefsDirty||readerPortraitDirty||readerProgressDirty)return false;
 }
 return true;
}
static bool pocketCapture(mp_resume::State& state){
 if(!pocketTestIdle()||!pocketFlushReader())return false;
 state=mp_resume::State{};
 if(page==readerPage){
  if(!readerReady||!storageMounted||!storageVerified||readerEpoch!=sdAdminEpoch||!readerBoundary(readerStart)||!sdPathValid(readerPath))return false;
  state.view=mp_resume::View::Reader;state.offset=readerStart;state.portrait=readerPortrait;state.full=readerFull;
  memcpy(state.identity,readerIdentity,32);memcpy(state.path,readerPath.c_str(),readerPath.length()+1);
 }else if(page==3)state.view=mp_resume::View::Network;
 return mp_resume::valid(state);
}
static bool pocketTestStore(const mp_resume::State& state){
 uint8_t bytes[mp_resume::Size],check[mp_resume::Size];if(!mp_resume::encode(state,bytes))return false;
 Preferences n;if(!n.begin("mp_pocket_test",false))return false;
 bool ok=n.putBytes("resume",bytes,sizeof(bytes))==sizeof(bytes)&&n.getBytesLength("resume")==sizeof(check)&&n.getBytes("resume",check,sizeof(check))==sizeof(check)&&!memcmp(bytes,check,sizeof(bytes));
 n.end();return ok;
}
static bool pocketTestLoad(mp_resume::State& state){
 uint8_t bytes[mp_resume::Size];Preferences n;if(!n.begin("mp_pocket_test",true))return false;
 bool ok=n.getBytesLength("resume")==sizeof(bytes)&&n.getBytes("resume",bytes,sizeof(bytes))==sizeof(bytes);
 n.end();return ok&&mp_resume::decode(bytes,sizeof(bytes),state);
}
static bool pocketTestRestore(const mp_resume::State& state){
 if(!pocketTestIdle()||!pocketFlushReader()||!mp_resume::valid(state))return false;
 if(state.view!=mp_resume::View::Reader){page=unsigned(state.view);focus=-1;draw();return true;}
 if(!storageMounted||!storageVerified||!sdPathValid(state.path)||!readerSupported(state.path))return false;
 readerOpen(state.path);readerPrepare();
 if(!readerReady||!mp_resume::matchReader(state,readerIdentity,readerFirst,readerLength,readerBoundary(state.offset))){
  // Do not write an offset for a changed or missing book.
  readerRelease();page=0;focus=-1;draw();return false;
 }
 readerStart=state.offset;readerPortrait=state.portrait;readerFull=state.full;
 readerSettings=false;readerNavMode=0;readerPositionDirty=false;readerLayoutDirty=true;readerAuto.reset();
 focus=-1;draw();return readerFrameReady;
}
static void pocketTestCommand(const char* command){
 ecoCpuBusy();mp_resume::State state;bool ok=false;
 if(!strcmp(command,"MP POCKET SAVE"))ok=pocketCapture(state)&&pocketTestStore(state);
 else if(!strcmp(command,"MP POCKET CHECK"))ok=pocketTestLoad(state);
 else if(!strcmp(command,"MP POCKET RESTORE"))ok=pocketTestLoad(state)&&pocketTestRestore(state);
 Serial.printf("MP_POCKET_TEST=%s\nMP_POCKET_VIEW=%u\nMP_POCKET_OFFSET=%lu\nMP_POCKET_POWER_OFF=0\nMP_POCKET_END=%s\n",ok?"OK":"ERROR",unsigned(state.view),(unsigned long)state.offset,ok?"OK":"ERROR");
}
static const ReaderFont& readerFont(){return readerFonts[readerPrefs.family*7+readerPrefs.size];}
static unsigned readerGlyphIndex(uint32_t cp){
 if(cp>=32&&cp<=255&&!(cp>=127&&cp<160))return cp-32;
 for(unsigned i=0;i<sizeof(readerExtra)/sizeof(readerExtra[0]);i++)if(cp==readerExtra[i])return 224+i;
 return '?' - 32;
}
static bool readerSpace(uint32_t cp){return cp==' '||cp==9||cp==160;}
static int readerAdvance(uint32_t cp){
 const ReaderFont& f=readerFont();return cp==9?4*f.glyph[0].width:f.glyph[readerGlyphIndex(cp)].width;
}
struct ReaderLine {uint32_t begin,end,next;int width,spaces;bool wrapped;};
static ReaderLine readerLine(uint32_t start,uint32_t limit,int maxWidth){
 ReaderLine r={start,start,start,0,0,false};
 uint32_t at=start,breakAt=start,breakEnd=start;int breakWidth=0,breakSpaces=0;bool inSpace=false;
 while(at<limit){
  uint32_t before=at,cp=readerDecode(at,limit);
  if(cp==10||cp==13){
   if(cp==13&&at<limit&&readerData[at]==10)at++;
   r.next=at;return r;
  }
  bool space=readerSpace(cp);int advance=readerAdvance(cp);
  if(space&&!inSpace&&before>start){breakEnd=before;breakWidth=r.width;breakSpaces=r.spaces;breakAt=at;}
  else if(space&&inSpace&&breakEnd>start)breakAt=at;
  if(r.width+advance>maxWidth&&before>start){
   if(breakEnd>start){
    r.end=breakEnd;r.width=breakWidth;r.spaces=breakSpaces;r.next=breakAt;
    while(r.next<limit){uint32_t k=r.next;if(!readerSpace(readerDecode(k,limit)))break;r.next=k;}
   }else r.next=before;
   r.wrapped=true;return r;
  }
  r.width+=advance;if(space)r.spaces++;
  r.end=at;r.next=at;inSpace=space;
 }
 return r;
}
static int readerLineStep(){const int h=readerFont().height;return max(h,(h*readerLeads[readerPrefs.leading]+99)/100);}
static int readerViewHeight(){return readerFull?H:H-216;}
static int readerLineCount(){int h=readerViewHeight()-2*readerMargins[readerPrefs.margin]-(readerFull&&(readerPrefs.indicator||(readerFullProgress&&readerProgressMode!=3))?24:0);return max(1,(h-readerFont().height)/readerLineStep()+1);}
static int readerLineWidth(){return mp_reader_ui::textWidth(W,readerMargins[readerPrefs.margin],readerFull);}
static int readerLinkAt(uint32_t offset){
 if(!readerNavigation)return -1;
 // Link records are emitted in text order (non-nested XHTML anchors).
 unsigned lo=0,hi=readerNavigation->links;
 while(lo<hi){unsigned mid=(lo+hi)/2;if(readerNavigation->link[mid].end<=offset)lo=mid+1;else hi=mid;}
 if(lo<readerNavigation->links){const auto& l=readerNavigation->link[lo];if(l.begin<=offset&&offset<l.end&&l.target!=UINT32_MAX)return int(lo);}
 return -1;
}
static bool readerMatchAt(uint32_t at){
 if(!readerSearched||!readerHits.count)return false;
 // Matches are sorted; fixed query length means end offsets nondecreasing.
 unsigned lo=0,hi=readerHits.count;
 while(lo<hi){unsigned mid=(lo+hi)/2;if(readerHits.hit[mid].end<=at)lo=mid+1;else hi=mid;}
 return lo<readerHits.count&&readerHits.hit[lo].begin<=at;
}
static void readerDrawLine(const ReaderLine& line,int x,int y,int maxWidth){
 const ReaderFont& font=readerFont();
 int extra=readerPrefs.justify&&line.wrapped&&line.spaces>0?max(0,maxWidth-line.width):0,spaces=line.spaces;
 for(uint32_t at=line.begin;at<line.end;){
  uint32_t before=at,cp=readerDecode(at,line.end);const auto& g=font.glyph[readerGlyphIndex(cp)];
  if(!readerSpace(cp)){
   const uint8_t* bits=font.bits+g.offset;int stride=(g.width+7)/8;
   for(int row=0;row<font.height;row++){
    for(int col=0;col<g.width;){
     if(!(bits[row*stride+col/8]&(0x80>>(col%8)))){col++;continue;}
     int from=col++;while(col<g.width&&(bits[row*stride+col/8]&(0x80>>(col%8))))col++;
     readerFrame.drawFastHLine(x+from,y+row,col-from,TFT_BLACK);
    }
   }
  }
  int adv=readerAdvance(cp);
  if(readerLinkAt(before)>=0&&!readerSpace(cp))readerFrame.drawFastHLine(x,y+font.height-1,adv,TFT_BLACK);
  if(readerMatchAt(before)&&!readerSpace(cp))readerFrame.drawFastHLine(x,y+font.height-3,adv,TFT_BLACK);
  x+=adv;
  if(readerSpace(cp)&&spaces){int share=extra/spaces;x+=share;extra-=share;spaces--;}
 }
}
static uint32_t readerIntervalMs(){return uint32_t(readerPrefs.interval)*(readerPrefs.minutes?60000UL:1000UL);}
static void readerResetTimer(){readerAuto.reset();readerShownSeconds=-1;}
static bool readerAutoEligible(){return mp_reader_auto::eligible(readerPrefs.automatic,readerReady,readerFrameReady,readerSettings,readerNavMode!=0,readerStart,readerEnd,readerLength);}
static void readerAutoLog(const char* event){Serial.printf("MP_READER_AUTO=%s,ON=%u,INTERVAL_MS=%lu,START=%lu,END=%lu,LENGTH=%lu,FULL=%u\n",event,unsigned(readerPrefs.automatic),(unsigned long)readerIntervalMs(),(unsigned long)readerStart,(unsigned long)readerEnd,(unsigned long)readerLength,unsigned(readerFull));}
static void readerViewport(){
 if(!readerReady||readerSettings||readerNavMode||!readerLayoutDirty)return;
 readerLayoutDirty=false;readerFrameReady=false;
 int vw=W,vh=readerViewHeight();
 if(readerFrame.width()!=vw||readerFrame.height()!=vh||!readerFrame.getBuffer()){
  readerFrame.deleteSprite();readerFrame.setColorDepth(16);readerFrame.setPsram(true);
  if(!readerFrame.createSprite(vw,vh)){readerStatus="Book buffer unavailable";readerFull=false;return;}
 }
 readerFrame.fillSprite(TFT_WHITE);
 int margin=readerMargins[readerPrefs.margin],y=margin,lines=readerLineCount();
 uint32_t at=readerStart;
 for(int i=0;i<lines&&at<readerLength;i++){
  ReaderLine line=readerLine(at,readerLength,readerLineWidth());
  readerDrawLine(line,margin,y,readerLineWidth());if(line.next<=at)break;
  at=line.next;y+=readerLineStep();delay(1);
 }
 readerEnd=at;readerFrameReady=true;readerStatus="OK";
 if(readerEnd>=readerLength&&readerPrefs.automatic){readerAuto.reset();readerAutoLog("EOF");}
 Serial.printf("MP_READER_PAGE=%lu,%lu,%lu\n",(unsigned long)readerStart,(unsigned long)readerEnd,(unsigned long)readerLength);
}
static void readerChanged(bool restart){
 readerPositionDirty=true;readerChangedAt=millis();readerLayoutDirty=true;
 if(restart)readerResetTimer();
}
static bool readerNext(bool automatic=false){
 if(!readerReady||!readerFrameReady||readerEnd>=readerLength||readerEnd<=readerStart)return false;
 if(readerHistoryCount==128){memmove(readerHistory,readerHistory+1,127*sizeof(uint32_t));readerHistoryCount=127;}
 readerHistory[readerHistoryCount++]=readerStart;readerStart=readerEnd;readerChanged(automatic||readerPrefs.reset);return true;
}
static bool readerPrev(){
 if(!readerReady||readerStart<=readerFirst)return false;
 if(readerHistoryCount)readerStart=readerHistory[--readerHistoryCount];
 else{
  // Bounded fallback after reopening or typography changes; search from a
  // nearby paragraph or valid UTF-8 boundary, retaining only recent lines.
  uint32_t anchor=readerStart>16384?max(readerFirst,readerStart-16384):readerFirst;
  while(anchor<readerStart&&(readerData[anchor]&0xc0)==0x80)anchor++;
  uint32_t at=anchor;
  if(anchor>readerFirst)for(uint32_t q=anchor;q<readerStart&&q<anchor+2048;q++)if(readerData[q]==10){at=q+1;break;}
  unsigned count=0,keep=min(64,readerLineCount());uint32_t recent[64]={};
  while(at<readerStart){
   recent[count%keep]=at;count++;
   uint32_t next=readerLine(at,readerStart,readerLineWidth()).next;if(next<=at)break;at=next;if(count%32==0)delay(1);
  }
  if(!count)return false;readerStart=recent[(count>keep?count-keep:0)%keep];
 }
 readerChanged(readerPrefs.reset);return true;
}
static void readerReflow(){readerHistoryCount=0;readerLayoutDirty=true;readerResetTimer();}
static void readerToggleOrientation(){readerPortrait=!readerPortrait;readerPortraitDirty=true;readerReflow();readerSavePrefs();}
static uint8_t readerDisplayRotation(){return readerPortrait?uint8_t((rotation+1)%4):rotation;}
static Rect readerHomeButton(){return {350,H-46,150,36};}
static Rect readerControl(int i){int step=(W-24)/6;return {12+i*step,H-98,step-4,36};}
static int readerSettingsY(int row){return 112+row*(readerPortrait?78:36);}
static Rect readerSettingButton(int row,int col){
 if(readerPortrait)return {W-230+col*74,readerSettingsY(row)+28,68,32};
 return {548+col*126,readerSettingsY(row),116,32};
}
static Rect readerSettingsDone(){return readerControl(0);}
static Rect readerOrientationButton(){return {W/3+5,H-46,W/3-10,36};}
static Rect readerExitButton(){return {10,H-46,W/3-15,36};}
static Rect readerReloadButton(){return {2*W/3+5,H-46,W/3-15,36};}
static void readerToggleFull(){if(readerReady){readerFull=!readerFull;readerReflow();}}
static void readerBackToFiles(){filesPath=sdParent(readerPath);filesReset();readerRelease();page=filesPage;}
static String readerIntervalLabel(){return String(readerPrefs.interval)+(readerPrefs.minutes?" min":" s");}
static void readerSettingsScreen(){
 viewText("READER SETTINGS",24,76,W-48,32);
 const char* labels[]={"FONT","FONT SIZE","LINE SPACING","MARGINS","ALIGNMENT","AUTO PAGE","INTERVAL","COUNTDOWN","RESET TIMER"};
 String values[]={String(readerFamilyNames[readerPrefs.family]),String(readerSizes[readerPrefs.size])+" px",String(readerLeads[readerPrefs.leading]/100.0f,1),String(readerMargins[readerPrefs.margin])+" px",readerPrefs.justify?viewTr("JUSTIFY"):viewTr("LEFT"),viewTr(readerPrefs.automatic?"ON":"OFF"),readerIntervalLabel(),viewTr(readerPrefs.indicator?"ON":"OFF"),viewTr(readerPrefs.reset?"ON":"OFF")};
 for(int i=0;i<9;i++){
  int y=readerSettingsY(i);
  viewText(labels[i],24,y,readerPortrait?W-48:285,28,true);readerTocLabel(values[i].c_str(),readerPortrait?24:320,y+(readerPortrait?28:0),readerPortrait?W-260:220,28,true);
  if(i==0||i==1||i==2||i==3||i==6){viewButton(readerSettingButton(i,0),"-");viewButton(readerSettingButton(i,1),"+");if(i==6)viewButton(readerSettingButton(i,2),readerPrefs.minutes?"MIN":"SEC");}
  else viewButton(readerSettingButton(i,0),readerPortrait?"OK":"CHANGE");
 }
 viewButton(readerSettingsDone(),"BACK");
 if(readerReady){
  button(readerSaverPreviewButton(),uiLang==UiLang::PL?"PODGLAD":"SAVER PREVIEW");
  button(readerPocketTestButton(),uiLang==UiLang::PL?"TEST SNU":"TEST SLEEP");
  if(saverMessage.length()&&saverMessage!="OK")Serial.println("MP_READER_SAVER_STATUS="+saverMessage);
 }
}
static bool readerSettingsTouch(int x,int y){
 if(readerSettingsDone().contains(x,y)){readerSettings=false;readerSavePrefs();readerReflow();readerAutoLog("SETTINGS");return true;}
 for(int row=0;row<9;row++)for(int col=0;col<3;col++)if(readerSettingButton(row,col).contains(x,y)){
  int d=col==0?-1:1;
  if(row==0&&col<2)readerPrefs.family=(readerPrefs.family+readerFamilyCount+d)%readerFamilyCount;
  else if(row==1&&col<2)readerPrefs.size=constrain(int(readerPrefs.size)+d,0,6);
  else if(row==2&&col<2)readerPrefs.leading=constrain(int(readerPrefs.leading)+d,0,4);
  else if(row==3&&col<2)readerPrefs.margin=constrain(int(readerPrefs.margin)+d,0,7);
  else if(row==6){
   if(col==2){if(readerPrefs.minutes){readerPrefs.interval=constrain(int(readerPrefs.interval)*60,5,600);readerPrefs.minutes=0;}else{readerPrefs.interval=constrain((int(readerPrefs.interval)+59)/60,1,60);readerPrefs.minutes=1;}}
   else readerPrefs.interval=constrain(int(readerPrefs.interval)+d,readerPrefs.minutes?1:5,readerPrefs.minutes?60:600);
  }
  else if(col==0){if(row==4)readerPrefs.justify^=1;else if(row==5){readerPrefs.automatic^=1;readerResetTimer();readerAutoLog("TOGGLE");}else if(row==7)readerPrefs.indicator^=1;else if(row==8)readerPrefs.reset^=1;}
  readerPrefsDirty=true;return true;
 }
 return false;
}

static unsigned readerBookPct(uint32_t at){return readerLength>readerFirst?unsigned(uint64_t(at-readerFirst)*100/(readerLength-readerFirst)):0;}
static int readerChapterAt(uint32_t at){
 if(!readerNavigation||!readerNavigation->chapters)return -1;
 int found=-1;for(unsigned i=0;i<readerNavigation->chapters;i++){if(readerNavigation->chapter[i].offset>at)break;found=i;}return found;
}
static uint32_t readerChapterEnd(int index){return readerNavigation&&index>=0&&unsigned(index+1)<readerNavigation->chapters?readerNavigation->chapter[index+1].offset:readerLength;}
static String readerProgressText(){
 if(!readerReady||!readerLength||readerProgressMode==3)return "";
 unsigned pct=readerEnd>=readerLength?100:readerBookPct(readerStart);
 if(readerProgressMode==2)return String(viewTr("POS"))+" "+String(readerStart-readerFirst)+"/"+String(readerLength-readerFirst)+" | "+String(pct)+"%";
 String value=String(viewTr("BOOK"))+" "+String(pct)+"%";
 int i=readerChapterAt(readerStart);
 if(readerProgressMode==0&&i>=0){uint32_t start=readerNavigation->chapter[i].offset,end=readerChapterEnd(i);unsigned part=end>start?unsigned(uint64_t(min(readerEnd,end)-start)*100/(end-start)):100;value+=" | "+String(viewTr("CH"))+" "+String(i+1)+"/"+String(readerNavigation->chapters)+" "+String(part)+"%";}
 return value;
}
static void readerProgressDraw(int y){
 String progress=readerProgressText();if(progress.length())readerTocLabel(progress.c_str(),16,y-2,W-(readerPortrait?155:335),21,true);
}
static void readerCloseNav(){readerNavMode=0;readerResetTimer();}
static void readerJump(uint32_t pos,bool remember=true){
 if(!readerReady||readerLength<=readerFirst)return;
 pos=constrain(pos,readerFirst,readerLength-1);while(pos>readerFirst&&(readerData[pos]&0xc0)==0x80)pos--;
 if(pos!=readerStart){
  if(remember){if(readerJumpCount==32){memmove(readerJumpBack,readerJumpBack+1,31*sizeof(uint32_t));readerJumpCount=31;}readerJumpBack[readerJumpCount++]=readerStart;}
  readerStart=pos;readerHistoryCount=0;readerChanged(true);
 }
 readerCloseNav();
}
static uint32_t readerLastPage(){
 uint32_t anchor=readerLength>16384?max(readerFirst,readerLength-16384):readerFirst;
 while(anchor<readerLength&&(readerData[anchor]&0xc0)==0x80)anchor++;
 unsigned keep=min(64,readerLineCount()),count=0;uint32_t recent[64]={};
 for(uint32_t at=anchor;at<readerLength;){recent[count%keep]=at;count++;auto next=readerLine(at,readerLength,readerLineWidth()).next;if(next<=at)break;at=next;if(count%32==0)delay(1);}
 return count?recent[(count>keep?count-keep:0)%keep]:readerFirst;
}
static bool readerFollowLink(int x,int y){
 if(!readerReady||!readerFrameReady||!readerNavigation)return false;
 int margin=readerMargins[readerPrefs.margin];y-=readerFull?0:96;y-=margin;if(y<0||x<margin)return false;
 int row=y/readerLineStep();if(row>=readerLineCount()||y%readerLineStep()>=readerFont().height)return false;
 uint32_t at=readerStart;
 for(int i=0;i<row&&at<readerEnd;i++){uint32_t next=readerLine(at,readerLength,readerLineWidth()).next;if(next<=at)return false;at=next;}
 if(at>=readerEnd)return false;
 auto line=readerLine(at,readerLength,readerLineWidth());int left=margin,extra=readerPrefs.justify&&line.wrapped&&line.spaces>0?max(0,readerLineWidth()-line.width):0,spaces=line.spaces;
 for(at=line.begin;at<line.end;){
  uint32_t before=at,cp=readerDecode(at,line.end);int adv=readerAdvance(cp);
  if(readerSpace(cp)&&spaces){int share=extra/spaces;adv+=share;extra-=share;spaces--;}
  if(x>=left&&x<left+adv){int i=readerLinkAt(before);if(i>=0&&!readerSpace(cp)){readerJump(readerNavigation->link[i].target);return true;}return false;}
  left+=adv;
 }
 return false;
}
static Rect readerNavButton(int i){int cols=readerPortrait?1:2,step=(W-40)/cols;return {20+(i%cols)*step,116+(i/cols)*44,step-8,38};}
static int readerTocRows(){return readerPortrait?15:6;}
static Rect readerTocRow(int i){return {20,112+i*44,W-40,40};}
static Rect readerNavBottom(int i){int step=(W-30)/3;return {15+i*step,H-98,step-5,36};}
static Rect readerNumKey(int i){int step=(W-40)/6;return {20+(i%6)*step,190+(i/6)*52,step-6,42};}
static bool readerNavEnabled(int i){
 if(i==2)return readerNavigation&&readerNavigation->toc;
 if(i==3)return readerChapterAt(readerStart)>0;
 if(i==4){int c=readerChapterAt(readerStart);return c>=0&&unsigned(c+1)<readerNavigation->chapters;}
 if(i==7)return readerJumpCount>0;
 if(i==11)return readerMarksWritable;
 if(i==14)return readerSearched&&mp_reader_tools::previous(readerHits,readerStart)>=0;
 if(i==15)return readerSearched&&mp_reader_tools::next(readerHits,readerStart)>=0;
 return true;
}
static const char* readerNavLabels[]={"BEGINNING","END","TABLE OF CONTENTS","PREV CHAPTER","NEXT CHAPTER","PERCENT","POSITION","RETURN TO PLACE","PROGRESS","FULL PROGRESS","CLOSE","ADD BOOKMARK","BOOKMARKS","SEARCH","PREV MATCH","NEXT MATCH"};
// TOC uses existing generated DejaVu Sans 20px Polish glyphs, independent
// of book font preferences. Draw only inside the measured title rectangle.
static void readerBitmapLabel(const char* label,int x,int y,int width,int height,const ReaderFont& font,uint16_t color,bool center){
 const auto* bytes=reinterpret_cast<const uint8_t*>(label);
 uint32_t len=strlen(label);
 auto advance=[&](uint32_t cp){return int(font.glyph[readerGlyphIndex(cp)].width);};
 auto fit=mp_reader_label::fit(bytes,len,width,advance);
 if(center){
  int used=fit.ellipsis?advance(0x2026):0;
  for(uint32_t at=0;at<fit.end;)used+=advance(mp_reader_label::decode(bytes,at,fit.end));
  x+=max(0,(width-used)/2);
 }
 auto glyph=[&](uint32_t cp){
  const auto& g=font.glyph[readerGlyphIndex(cp)];const uint8_t* bits=font.bits+g.offset;int stride=(g.width+7)/8;
  for(int row=0;row<font.height&&row<height;row++){
   for(int col=0;col<g.width;){
    if(!(bits[row*stride+col/8]&(0x80>>(col%8)))){col++;continue;}
    int from=col++;while(col<g.width&&(bits[row*stride+col/8]&(0x80>>(col%8))))col++;
    M5.Display.drawFastHLine(x+from,y+row,col-from,color);
   }
  }
  x+=g.width;
 };
 y+=max(0,(height-int(font.height))/2);
 for(uint32_t at=0;at<fit.end;)glyph(mp_reader_label::decode(bytes,at,fit.end));
 if(fit.ellipsis)glyph(0x2026);
}
static void readerTocLabel(const char* label,int x,int y,int width,int height,bool small,uint16_t color){
 readerBitmapLabel(label,x,y,width,height,readerFonts[1*7+(small?0:1)],color,false);
}
static void readerButtonLabel(const char* label,Rect r){
 // Reader uses a lighter pre-rasterized UI face; gallery retains accepted Bold.
 // Choose largest fitting font, centered; never change book font preferences.
 int width=r.w-10,height=r.h-4;
 // Restore the original native 2x font in English reader controls when it fits.
 // Non-ASCII keyboard keys and exceptionally narrow labels keep the safe bitmap.
 if(page==readerPage&&uiLang==UiLang::EN&&mp_reader_ui::nativeAscii(label)){
  auto& d=M5.Display;
  d.setTextSize(2);
  int tw=d.textWidth(label),th=d.fontHeight();
  if(tw<=width&&th<=height){
   textAt(label,r.x+(r.w-tw)/2,r.y+(r.h-th)/2,2,TFT_WHITE,TFT_BLACK);
   return;
  }
 }
 const auto* bytes=reinterpret_cast<const uint8_t*>(label);uint32_t len=strlen(label);
 const ReaderFont* choices=page==readerPage?readerMediumButtonFonts:readerButtonFonts;
 const ReaderFont* selected=&choices[0];
 for(int i=2;i>=0;i--){
  const ReaderFont& font=choices[i];if(font.height>height)continue;
  auto advance=[&](uint32_t cp){return int(font.glyph[readerGlyphIndex(cp)].width);};
  auto fit=mp_reader_label::fit(bytes,len,width,advance);
  if(fit.end==len&&!fit.ellipsis){selected=&font;break;}
 }
 readerBitmapLabel(label,r.x+5,r.y+2,width,height,*selected,TFT_WHITE,true);
}


// Extra navigation modes: 5 bookmarks, 6 delete confirmation,
// 7 query keyboard, 8 search results.
static int readerToolRows(){return readerPortrait?14:6;}
static Rect readerToolRow(int i){return {20,126+i*50,W-40,48};}
static Rect readerMarkDelete(int i){Rect r=readerToolRow(i);return {r.x+r.w-82,r.y+5,77,38};}
static Rect readerMarkOpen(int i){Rect r=readerToolRow(i);r.w-=88;return r;}
static Rect readerToolBottom(int i){int step=(W-24)/5;return {12+i*step,H-98,step-4,36};}
static Rect readerSearchKey(int i){int step=(W-30)/10;return {15+(i%10)*step,166+(i/10)*46,step-4,42};}
static const char* const readerKeys[]={
 "1","2","3","4","5","6","7","8","9","0",
 "q","w","e","r","t","y","u","i","o","p",
 "a","s","d","f","g","h","j","k","l","z",
 "x","c","v","b","n","m","ą","ć","ę","ł",
 "ń","ó","ś","ź","ż","-",".","'"
};
static constexpr unsigned readerKeyCount=sizeof(readerKeys)/sizeof(readerKeys[0]);
static const char* readerSearchActions[]={"SPACE","DEL","CLEAR","FIND","BACK"};
static void readerToolButton(Rect r,const char* label){
 viewButton(r,label);
}
static String readerSnippet(uint32_t offset,bool context){
 if(!readerReady||offset>=readerLength)return "";
 uint32_t at=offset;
 if(context)for(unsigned i=0;i<12&&at>readerFirst;i++){at--;while(at>readerFirst&&(readerData[at]&0xc0)==0x80)at--;}
 String out;bool pending=false;
 for(unsigned i=0;at<readerLength&&i<112;i++){
  uint32_t before=at,cp=readerDecode(at,readerLength);
  if(mp_reader_tools::space(cp)){pending=out.length()>0;continue;}
  if(pending){out+=' ';pending=false;}
  for(uint32_t q=before;q<at;q++)out+=char(readerData[q]);
 }
 return out;
}
static String readerToolMeta(uint32_t at){
 String result=String(readerBookPct(at))+"%";
 int c=readerChapterAt(at);
 if(c>=0)result+=" | "+String(readerNavigation->chapter[c].label);
 return result;
}
static void readerAddMark(){
 auto m=readerMarks;int i=mp_reader_tools::add(m,readerStart);
 if(i<0)readerToolStatus="BOOKMARK LIMIT";
 else if(m.count==readerMarks.count)readerToolStatus="ALREADY SAVED";
 else if(readerStoreMarks(m))readerToolStatus="SAVED";
 readerNavMode=5;readerListStart=i<0?0:(unsigned(i)/readerToolRows())*readerToolRows();
}
static void readerRunSearch(){
 mp_reader_tools::Pattern pattern;
 if(!mp_reader_tools::prepare(pattern,reinterpret_cast<const uint8_t*>(readerQuery.c_str()),readerQuery.length())){readerToolStatus="ENTER 1-64 CHARACTERS";return;}
 readerSearchOrigin=readerStart;
 mp_reader_tools::find(readerData,readerFirst,readerLength,pattern,readerHits,[](){delay(1);});
 readerSearched=true;readerListStart=0;readerNavMode=8;readerToolStatus="";readerLayoutDirty=true;
 Serial.printf("MP_READER_SEARCH=%u,MORE=%d\n",readerHits.count,readerHits.more?1:0);
}
static void readerToolScreen(){
 if(readerNavMode==6){
  viewText("DELETE BOOKMARK?",24,76,W-48,32);
  if(readerDeleteIndex<readerMarks.count){
   uint32_t pos=readerMarks.offsets[readerDeleteIndex];String snippet=readerSnippet(pos,false),meta=readerToolMeta(pos);
   readerTocLabel(snippet.c_str(),24,136,W-48,40);readerTocLabel(meta.c_str(),24,182,W-48,32,true);
  }
  viewText("Book text is not modified.",24,240,W-48,30,true);
  readerToolButton(readerToolBottom(0),"CANCEL");readerToolButton(readerToolBottom(4),"DELETE");return;
 }
 if(readerNavMode==7){
  viewText("SEARCH TEXT",24,76,W-48,32);
  readerTocLabel(viewTr(readerToolStatus.c_str()),24,108,W-48,24,true);
  M5.Display.drawRect(20,134,W-40,30,TFT_BLACK);
  readerTocLabel(readerQuery.c_str(),26,136,W-52,26);
  for(unsigned i=0;i<readerKeyCount;i++)readerToolButton(readerSearchKey(i),readerKeys[i]);
  for(int i=0;i<5;i++)readerToolButton(readerToolBottom(i),readerSearchActions[i]);return;
 }
 bool marks=readerNavMode==5;
 viewText(marks?"BOOKMARKS":"SEARCH RESULTS",24,76,W-125,32);
 unsigned count=marks?readerMarks.count:readerHits.count;
 String total=String(count)+(!marks&&readerHits.more?"+":"");
 textAt(total,W-90,86,2);
 if(marks){String status=readerToolStatus;if(!readerMarksWritable&&!status.length())status="MARKS READ ONLY";readerTocLabel(viewTr(status.c_str()),24,103,W-48,22,true);}
 else readerTocLabel(readerQuery.c_str(),24,103,W-48,22,true);
 if(!count)viewText(marks?"No bookmarks":"No matches",24,150,W-48,30);
 for(int i=0;i<readerToolRows()&&readerListStart+i<count;i++){
  unsigned index=readerListStart+i;uint32_t pos=marks?readerMarks.offsets[index]:readerHits.hit[index].begin;
  Rect r=marks?readerMarkOpen(i):readerToolRow(i);
  M5.Display.drawRect(r.x,r.y,r.w,r.h,TFT_BLACK);
  String snippet=readerSnippet(pos,!marks),meta=readerToolMeta(pos);
  readerTocLabel(snippet.c_str(),r.x+6,r.y+1,r.w-12,25);
  readerTocLabel(meta.c_str(),r.x+6,r.y+26,r.w-12,21,true);
  if(marks&&readerMarksWritable)readerToolButton(readerMarkDelete(i),"DEL");
 }
 if(readerListStart)readerToolButton(readerToolBottom(0),"PREV");
 readerToolButton(readerToolBottom(1),"BACK");
 if(!marks){readerToolButton(readerToolBottom(2),"NEW");readerToolButton(readerToolBottom(3),"ORIGIN");}
 if(readerListStart+readerToolRows()<count)readerToolButton(readerToolBottom(4),"NEXT");
}
static bool readerToolTouch(int x,int y){
 if(readerNavMode==6){
  if(readerToolBottom(0).contains(x,y)){readerNavMode=5;return true;}
  if(readerToolBottom(4).contains(x,y)){
   auto m=readerMarks;
   if(mp_reader_tools::remove(m,readerDeleteIndex)&&readerStoreMarks(m))readerToolStatus="DELETED";
   if(readerListStart>=readerMarks.count&&readerListStart)readerListStart=((readerMarks.count?readerMarks.count-1:0)/readerToolRows())*readerToolRows();
   readerNavMode=5;return true;
  }return false;
 }
 if(readerNavMode==7){
  for(unsigned i=0;i<readerKeyCount;i++)if(readerSearchKey(i).contains(x,y)){
   if(readerQuery.length()+strlen(readerKeys[i])<=128){unsigned n=0;for(uint32_t at=0;at<readerQuery.length();n++)mp_reader_label::decode(reinterpret_cast<const uint8_t*>(readerQuery.c_str()),at,readerQuery.length());if(n<mp_reader_tools::QueryMax)readerQuery+=readerKeys[i];}
   readerToolStatus="";return true;
  }
  for(int i=0;i<5;i++)if(readerToolBottom(i).contains(x,y)){
   if(i==0){unsigned n=0;for(uint32_t at=0;at<readerQuery.length();n++)mp_reader_label::decode(reinterpret_cast<const uint8_t*>(readerQuery.c_str()),at,readerQuery.length());if(n<mp_reader_tools::QueryMax&&readerQuery.length()<128)readerQuery+=' ';}
   else if(i==1&&readerQuery.length()){unsigned at=readerQuery.length()-1;while(at&&(uint8_t(readerQuery[at])&0xc0)==0x80)at--;readerQuery.remove(at);}
   else if(i==2)readerQuery="";
   else if(i==3){readerRunSearch();return true;}
   else if(i==4){readerNavMode=1;}
   readerToolStatus="";return true;
  }return false;
 }
 bool marks=readerNavMode==5;unsigned count=marks?readerMarks.count:readerHits.count;
 for(int i=0;i<readerToolRows()&&readerListStart+i<count;i++){
  if(marks&&readerMarksWritable&&readerMarkDelete(i).contains(x,y)){readerDeleteIndex=readerListStart+i;readerNavMode=6;return true;}
  if((marks?readerMarkOpen(i):readerToolRow(i)).contains(x,y)){readerJump(marks?readerMarks.offsets[readerListStart+i]:readerHits.hit[readerListStart+i].begin);return true;}
 }
 if(readerListStart&&readerToolBottom(0).contains(x,y)){readerListStart=readerListStart>=unsigned(readerToolRows())?readerListStart-readerToolRows():0;return true;}
 if(readerToolBottom(1).contains(x,y)){readerNavMode=1;return true;}
 if(!marks&&readerToolBottom(2).contains(x,y)){readerNavMode=7;readerToolStatus="";readerQuery="";readerHits.count=0;readerHits.more=false;readerSearched=false;readerLayoutDirty=true;return true;}
 if(!marks&&readerToolBottom(3).contains(x,y)){readerJump(readerSearchOrigin,false);return true;}
 if(readerListStart+readerToolRows()<count&&readerToolBottom(4).contains(x,y)){readerListStart+=readerToolRows();return true;}
 return false;
}
static bool readerPageMarked(){
 if(!readerReady||!readerFrameReady)return false;
 for(unsigned i=0;i<readerMarks.count;i++)if(readerMarks.offsets[i]>=readerStart&&readerMarks.offsets[i]<readerEnd)return true;
 return false;
}
static void readerMarkIcon(bool full){
 if(!readerPageMarked())return;
 int x=mp_reader_ui::markX(W),y=full?mp_reader_ui::MarkTop:mp_reader_ui::NormalMarkTop,w=mp_reader_ui::MarkWidth,h=full?mp_reader_ui::MarkHeight:mp_reader_ui::NormalMarkHeight;
 auto& d=M5.Display;d.fillRect(x,y,w,h,TFT_BLACK);
 d.fillTriangle(x,y+h-1,x+w-1,y+h-1,x+w/2,y+h-1-h/3,TFT_WHITE);
}

static void readerNavScreen(){
 if(readerNavMode>=5){readerToolScreen();return;}
 if(readerNavMode==1){
  viewText("GO TO",24,76,W-48,32);
  for(int i=0;i<16;i++){
   Rect r=readerNavButton(i);if(!readerNavEnabled(i))continue;
   String label=viewTr(readerNavLabels[i]);
   if(i==8)label+=": "+String(viewTr(readerProgressMode==0?"BOTH":readerProgressMode==1?"BOOK":readerProgressMode==2?"POS":"OFF"));
   if(i==9)label+=": "+String(viewTr(readerFullProgress?"ON":"OFF"));
   viewButton(r,label.c_str());
  }
 }else if(readerNavMode==2){
  viewText("TABLE OF CONTENTS",24,76,W-48,32);
  if(readerNavigation)for(int i=0;i<readerTocRows()&&readerTocStart+i<readerNavigation->toc;i++){
   auto& item=readerNavigation->entry[readerTocStart+i];Rect r=readerTocRow(i);M5.Display.drawRect(r.x,r.y,r.w,r.h,TFT_BLACK);
   int indent=min(4,int(item.depth))*18;
   readerTocLabel(item.label,r.x+8+indent,r.y+2,r.w-64-indent,r.h-4);
   textAt(String(readerBookPct(item.offset))+"%",r.x+r.w-48,r.y+13,1);
  }
  if(readerTocStart)viewButton(readerNavBottom(0),"PREV");
  viewButton(readerNavBottom(1),"BACK");
  if(readerNavigation&&readerTocStart+readerTocRows()<readerNavigation->toc)viewButton(readerNavBottom(2),"NEXT");
 }else{
  viewText(readerNavMode==3?"GO TO PERCENT":"GO TO POSITION",24,76,W-48,32);
  textAt(readerNavMode==3?"0 - 100":("0 - "+String(readerLength-readerFirst-1)).c_str(),24,120,2);
  textAt(readerDigits.length()?readerDigits:"0",24,152,3);
  for(int i=0;i<12;i++){String v=i<10?String(i):i==10?"DEL":"GO";viewButton(readerNumKey(i),v.c_str());}
  viewButton(readerNavBottom(1),"BACK");
 }
}
static bool readerNavTouch(int x,int y){
 if(readerNavMode>=5)return readerToolTouch(x,y);
 if(readerNavMode==1){
  for(int i=0;i<16;i++)if(readerNavEnabled(i)&&readerNavButton(i).contains(x,y)){
   int c=readerChapterAt(readerStart);
   switch(i){
    case 0:readerJump(readerFirst);break;case 1:readerJump(readerLastPage());break;
    case 2:readerNavMode=2;readerTocStart=0;break;
    case 3:readerJump(readerNavigation->chapter[c-1].offset);break;
    case 4:readerJump(readerNavigation->chapter[c+1].offset);break;
    case 5:case 6:readerNavMode=i==5?3:4;readerDigits="";break;
    case 7:readerJump(readerJumpBack[--readerJumpCount],false);break;
    case 8:readerProgressMode=(readerProgressMode+1)%4;readerProgressDirty=true;readerLayoutDirty=true;readerSavePrefs();break;
    case 9:readerFullProgress=!readerFullProgress;readerProgressDirty=true;readerLayoutDirty=true;readerSavePrefs();break;
    case 10:readerCloseNav();break;
    case 11:readerAddMark();break;
    case 12:readerNavMode=5;readerListStart=0;readerToolStatus="";break;
    case 13:readerNavMode=readerSearched?8:7;readerListStart=0;readerToolStatus="";break;
    case 14:case 15:{int match=i==14?mp_reader_tools::previous(readerHits,readerStart):mp_reader_tools::next(readerHits,readerStart);if(match>=0)readerJump(readerHits.hit[match].begin);break;}
   }return true;
  }
 }else if(readerNavMode==2){
  for(int i=0;i<readerTocRows()&&readerNavigation&&readerTocStart+i<readerNavigation->toc;i++)if(readerTocRow(i).contains(x,y)){readerJump(readerNavigation->entry[readerTocStart+i].offset);return true;}
  if(readerNavBottom(0).contains(x,y)&&readerTocStart){readerTocStart=readerTocStart>=unsigned(readerTocRows())?readerTocStart-readerTocRows():0;return true;}
  if(readerNavBottom(2).contains(x,y)&&readerNavigation&&readerTocStart+readerTocRows()<readerNavigation->toc){readerTocStart+=readerTocRows();return true;}
  if(readerNavBottom(1).contains(x,y)){readerNavMode=1;return true;}
 }else{
  if(readerNavBottom(1).contains(x,y)){readerNavMode=1;return true;}
  for(int i=0;i<12;i++)if(readerNumKey(i).contains(x,y)){
   if(i<10){if(readerDigits.length()<8)readerDigits+=char('0'+i);}
   else if(i==10){if(readerDigits.length())readerDigits.remove(readerDigits.length()-1);}
   else{uint32_t n=readerDigits.toInt();if(readerNavMode==3){if(n>100)return true;readerJump(n==100?readerLastPage():readerFirst+uint64_t(readerLength-readerFirst)*n/100);}else if(n<readerLength-readerFirst)readerJump(readerFirst+n);}
   return true;
  }
 }
 return false;
}

static bool readerPageTouch(int x,int y){
 if(!readerReady||!readerFrameReady)return false;
 if(x<0||x>=W||y<0||y>=H||(!readerFull&&(y<96||y-96>=readerViewHeight())))return false;
 // A resolved hyperlink wins even in the left/right page-turn areas.
 if(readerFollowLink(x,y))return true;
 switch(mp_reader_touch::zone(x,y,W,H,readerFull,readerViewHeight())){
  case mp_reader_touch::Action::Previous:return readerPrev();
  case mp_reader_touch::Action::Next:return readerNext();
  case mp_reader_touch::Action::Controls:readerToggleFull();return true;
  default:return false;
 }
}
static bool readerTouch(int x,int y){
 if(readerNavMode)return readerNavTouch(x,y);
 if(readerFull)return readerPageTouch(x,y);
 if(readerSettings)return readerSettingsTouch(x,y);
 for(int i=0;i<6;i++)if(readerControl(i).contains(x,y)){
  if(i==0)readerBackToFiles();
  else if(readerReady){if(i==1)readerPrev();else if(i==2){saverMessage="";readerSettings=true;readerSavePosition();}else if(i==3)readerToggleFull();else if(i==4)readerNext();else if(i==5){readerNavMode=1;readerSavePosition();}}
  return true;
 }
 return readerPageTouch(x,y);
}
static int readerRemaining(){
 if(!readerAutoEligible())return -1;
 return int((readerAuto.remaining(millis(),readerIntervalMs())+999)/1000);
}
static void readerCountdown(){
 if(!readerPrefs.indicator||readerSettings||readerNavMode||!readerPrefs.automatic||!readerFrameReady)return;
 int sec=readerRemaining();if(sec<0)return;
 int bucket=(sec+4)/5*5;
 if(bucket==readerShownSeconds)return;readerShownSeconds=bucket;
 auto& d=M5.Display;int x=W-140,y=readerFull?H-19:H-118;
 d.fillRect(x,y,132,16,TFT_WHITE);textAt("~"+String(bucket)+" s",x,y,2);
}
static void readerScreen(){
 if(readerNavMode){readerNavScreen();return;}
 if(readerSettings){readerSettingsScreen();return;}
 viewText("READER",24,76,150,28);readerTocLabel(readerPath.c_str(),mp_reader_ui::NormalPathX,76,mp_reader_ui::normalPathWidth(W),20,true);
 if(readerFrameReady)readerFrame.pushSprite(0,96);else viewText(readerStatus.c_str(),24,184,W-48,32);
 readerMarkIcon(false);
 if(readerReady&&readerLength){
  readerProgressDraw(H-119);
  if(!readerPortrait){String status=readerPrefs.automatic?(readerEnd>=readerLength?"AUTO END":"AUTO "+readerIntervalLabel()):String(viewTr("AUTO OFF"));readerTocLabel(status.c_str(),W-320,H-121,170,21,true);}
 }
 const char* labels[]={"BACK","PREV","SET","FULL","NEXT",readerPortrait&&uiLang==UiLang::PL?"IDŹ DO":"GO TO"};
 for(int i=0;i<6;i++)if(i==0||readerReady){Rect r=readerControl(i);viewButton(r,labels[i]);}
 readerShownSeconds=-1;readerCountdown();
}
// Preview only. Decode fully in PSRAM, then show once. No power switch.
static bool saverRenderImage(M5Canvas& frame,const uint8_t* data,size_t n,unsigned kind){
 uint32_t iw=0,ih=0;if(!galleryDimensions(data,n,kind,iw,ih))return false;
 M5Canvas image(&M5.Display);image.setPsram(true);image.setColorDepth(16);
 if(!image.createSprite(iw,ih))return false;
 image.fillSprite(TFT_WHITE);bool ok=false;
 if(kind==1)ok=image.drawJpg(data,n,0,0,iw,ih,0,0,1.0f,1.0f);
 else if(kind==2)ok=image.drawPng(data,n,0,0,iw,ih,0,0,1.0f,1.0f);
 else if(kind==3)ok=image.drawBmp(data,n,0,0,iw,ih,0,0,1.0f,1.0f);
 else if(kind==4)ok=image.drawQoi(data,n,0,0,iw,ih,0,0,1.0f,1.0f);
 if(ok){image.setPivot(float(iw)/2,float(ih)/2);float scale=min(float(W)/iw,float(H)/ih);
 image.pushRotateZoom(&frame,float(W)/2,float(H)/2,0,scale,scale);}
 return ok;
}
static bool showSaverPreview(bool fromReader){
 if(setupActive||rebootAt||usbPutActive||sdUploadSeen||saverPreview){saverMessage="BUSY";return false;}
 ecoCpuBusy();
 if(!fromReader&&saverRecord=="L"){saverMessage="LAST SCREEN";return false;}
 M5Canvas frame(&M5.Display);frame.setPsram(true);frame.setColorDepth(16);
 if(!frame.createSprite(W,H)){saverMessage="NO MEMORY";return false;}
 frame.fillSprite(TFT_WHITE);bool ready=false;
 if(fromReader&&readerReady&&readerIsEpub(readerPath)&&storageMounted&&storageVerified&&readerEpoch==sdAdminEpoch&&sdPathValid(readerPath)){
  File f=SD.open(readerPath,FILE_READ);
  if(f&&!f.isDirectory()&&f.size()<=mp_epub::ArchiveMax){
   const mp_epub::IO io{&f,epubFileRead,epubAlloc,free,epubInflate,epubCRC,epubYield};
   mp_epub::Buffer cover(io);auto kind=mp_epub::readCover(io,f.size(),cover);f.close();
   if(kind!=mp_epub::CoverFormat::None)ready=saverRenderImage(frame,cover.p,cover.n,kind==mp_epub::CoverFormat::Jpeg?1:2);
  }else f.close();
 }else if(!fromReader&&saverRecord.startsWith("C/")&&storageMounted&&storageVerified){
  String path=saverRecord.substring(1);unsigned kind=galleryFormat(path);
  if(kind&&sdPathValid(path)){
   File f=SD.open(path,FILE_READ);size_t n=f&&!f.isDirectory()?f.size():0;
   if(n&&n<=galleryMaxBytes){
    uint8_t* data=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(data){size_t at=0;while(at<n){size_t want=min(n-at,size_t(4096));if(f.read(data+at,want)!=want)break;at+=want;delay(1);}f.close();
     if(at==n)ready=saverRenderImage(frame,data,n,kind);free(data);}
   }
   f.close();
  }
 }else if(!fromReader&&saverRecord=="B"){
  frame.setTextColor(TFT_BLACK,TFT_WHITE);frame.setTextSize(3);frame.setCursor(24,H/2-40);frame.print("MULTIPANEL / SP7UTO");
  frame.setTextSize(2);frame.setCursor(24,H/2+12);frame.print("POCKET SLEEP - PREVIEW");ready=true;
 }
 if(!ready){saverMessage="IMAGE UNAVAILABLE";Serial.println("MP_SAVER_PREVIEW=FALLBACK");return false;}
 M5.Display.startWrite();frame.pushSprite(0,0);M5.Display.endWrite();
 saverPreview=true;saverPreviewAt=millis();saverMessage="OK";readerAuto.reset();Serial.println("MP_SAVER_PREVIEW=OK");return true;
}
// Integrated test only. Radios must already be physically off; never change
// saved policy, arm a boot lock, enter sleep, or cut power in this build.
static bool pocketStartRehearsal(){
 if(pocketRehearsal||wifiAllowed||btAllowed||wifiApplyError||WiFi.getMode()!=WIFI_OFF||
  esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE||
  esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_UNINITIALIZED){
  saverMessage="TURN BOTH RADIOS OFF";return false;
 }
 mp_resume::State state;
 if(!pocketCapture(state)||!pocketTestStore(state)){saverMessage="CHECKPOINT ERROR";return false;}
 bool reader=state.view==mp_resume::View::Reader;
 // Missing/unsupported image retains current frame. No redraw during trial.
 bool image=showSaverPreview(reader);
 saverPreview=false;pocketTrialState=state;pocketRehearsal=true;pocketWaitDisplay=true;
 pocketWaitAt=millis();readerAuto.reset();
 Serial.printf("MP_POCKET_REHEARSE=START,IMAGE=%u,POWER_OFF=0\n",unsigned(image));
 return true;
}
static void pocketEndRehearsal(bool accepted,const char* why){
 pocketRehearsal=false;pocketWaitDisplay=false;pocketIgnoreB=true;
 readerAuto.reset();focus=-1;
 bool restored=accepted&&pocketTestRestore(pocketTrialState);
 if(!restored)draw();
 Serial.printf("MP_POCKET_REHEARSE=%s,RESTORE=%u,POWER_OFF=0\n",why,unsigned(restored));
}
static void pocketPollRehearsal(){
 if(Serial.available()){pocketEndRehearsal(false,"USB_CANCEL");return;}
 if(pocketWaitDisplay){
  if(M5.Display.displayBusy()){
   if(millis()-pocketWaitAt>=10000U)pocketEndRehearsal(false,"DISPLAY_TIMEOUT");
   return;
  }
  pocketWaitDisplay=false;pocketTrial.begin(millis());Serial.println("MP_POCKET_DISPLAY_READY=1");return;
 }
 auto result=pocketTrial.sample(millis(),M5.BtnB.isPressed());
 if(result==mp_pocket::TrialResult::Accepted)pocketEndRehearsal(true,"ACCEPTED");
 else if(result==mp_pocket::TrialResult::Rejected)pocketEndRehearsal(false,"TEST_CANCEL");
}
static bool readerEcoActive(){
 return readerEco&&!wifiApplyError&&mp_power::Policy(wifiAllowed,btAllowed,readerEco).quietReader(page==readerPage,setupActive,WiFi.getMode()==WIFI_OFF&&esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_IDLE&&esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_UNINITIALIZED);
}
// Session counters and bounded voltage history, no flash/SD writes.
static mp_power_stats::Counters powerStats;
static mp_power_history::History powerHistory;
static unsigned powerSelectedTab=0,powerHistoryWindow=2;
static constexpr uint64_t powerWindows[]={3600000ULL,21600000ULL,86400000ULL,604800000ULL};
static void powerStatsPoll(bool force=false){
 uint32_t now=millis();if(!force&&powerStats.initialized&&now-powerStats.last<1000U)return;
 bool wifi=WiFi.getMode()!=WIFI_OFF||wifiApplyError;
 bool bt=esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE||esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_UNINITIALIZED;
 bool reading=page==readerPage&&readerReady&&!readerSettings&&!readerNavMode&&!setupActive&&!saverPreview&&!pocketRehearsal;
 powerStats.update(now,{wifi,bt,reading,reading&&readerEco&&!wifi&&!bt,pocketRehearsal});
}
static void powerHistoryPoll(){
 // Opportunistic sampling only; never wake or interrupt ECO reading or I/O.
 if(setupActive||rebootAt||usbPutActive||sdUploadSeen||pocketRehearsal||saverPreview||readerEcoActive())return;
 uint64_t now=powerStats.elapsed;
 if(powerHistory.due(now))powerHistory.record(now,M5.Power.getBatteryVoltage());
}
static void powerHistoryCsv(){
 powerStatsPoll(true);
 Serial.println("MP_POWER_CSV_BEGIN");
 Serial.println("session_ms,voltage_mv,status");
 for(unsigned i=0;i<powerHistory.count();i++){
  const auto& p=powerHistory.at(i);
  if(p.mv>=0)Serial.printf("%llu,%d,OK\n",(unsigned long long)p.ms,int(p.mv));
  else Serial.printf("%llu,,INVALID\n",(unsigned long long)p.ms);
  if((i&31)==31)delay(1);
 }
 Serial.println("MP_POWER_CSV_END");
}
static String powerDuration(uint64_t ms){
 uint64_t sec=ms/1000;char buf[32];
 snprintf(buf,sizeof(buf),"%llu:%02u:%02u",(unsigned long long)(sec/3600),unsigned(sec/60%60),unsigned(sec%60));return String(buf);
}
static void powerDiagnostics(){
 powerStatsPoll(true);int mv=M5.Power.getBatteryVoltage(),pct=M5.Power.getBatteryLevel();
 Serial.printf("MP_POWER_ECO=%u\nMP_CPU_EXPERIMENT_ENABLED=%u\nMP_CPU_NORMAL_MHZ=%lu\nMP_CPU_ACTUAL_MHZ=%lu\nMP_CPU_TRANSITIONS=%lu\nMP_CPU_LOW_TOTAL_MS=%llu\nMP_CPU_FAULT=%u\n",unsigned(readerEco),unsigned(ecoCpuExperiment),(unsigned long)normalCpuMHz,(unsigned long)getCpuFrequencyMhz(),(unsigned long)ecoCpuTransitions,(unsigned long long)ecoCpuLowTotalMs,unsigned(ecoCpuFault));
 Serial.printf("MP_BATTERY_MV=%d\nMP_BATTERY_PCT_EST=%d\nMP_BATTERY_CURRENT_MA=NA\nMP_CHARGING=UNKNOWN\nMP_RUNTIME_EST=NA\n",mp_power_stats::validVoltage(mv)?mv:-1,mp_power_stats::validLevel(pct,mv)?pct:-1);
 Serial.printf("MP_SESSION_MS=%llu\nMP_OBSERVED_MS=%llu\nMP_UNKNOWN_MS=%llu\nMP_WIFI_ACTIVE_MS=%llu\nMP_BT_ACTIVE_MS=%llu\nMP_RF_OFF_MS=%llu\nMP_READER_MS=%llu\nMP_READER_ECO_MS=%llu\nMP_POCKET_TRIAL_MS=%llu\nMP_POWER_END=OK\n",(unsigned long long)powerStats.elapsed,(unsigned long long)powerStats.observed,(unsigned long long)powerStats.unknown,(unsigned long long)powerStats.wifi,(unsigned long long)powerStats.bt,(unsigned long long)powerStats.rfOff,(unsigned long long)powerStats.reader,(unsigned long long)powerStats.eco,(unsigned long long)powerStats.trial);
}
// Authenticated read-only pages. Build bounded output before sending headers;
// never write SD/NVS, trigger ADC sampling or change radio state.
static bool powerWebReady(){
 if(!setupAuthorized())return false;
 if(rebootAt||usbPutActive||sdUploadSeen||pocketRehearsal||saverPreview){
  server.send(503,"text/plain","BUSY");return false;
 }
 return true;
}
static void powerWebHeaders(){
 server.sendHeader("Cache-Control","no-store");
 server.sendHeader("X-Content-Type-Options","nosniff");
 server.sendHeader("Content-Security-Policy","default-src 'none'; style-src 'unsafe-inline'; frame-ancestors 'none'; form-action 'self'; base-uri 'none'");
}
static void powerWebCsv(){
 if(!powerWebReady())return;
 String csv;
 if(!csv.reserve(64+powerHistory.count()*42U)||!csv.concat("session_ms,voltage_mv,status\r\n")){server.send(503,"text/plain","LOW MEMORY");return;}
 for(unsigned i=0;i<powerHistory.count();i++){
  char row[48];int n=mp_power_web::csvRow(row,sizeof(row),powerHistory.at(i));
  if(n<0||!csv.concat(row)){server.send(503,"text/plain","LOW MEMORY");return;}
 }
 powerWebHeaders();
 server.sendHeader("Content-Disposition","attachment; filename=multipanel-power-history.csv");
 server.send(200,"text/csv; charset=utf-8",csv);
}
static void powerWebPage(){
 if(!powerWebReady())return;
 int range=mp_power_web::windowIndex(server.arg("h").c_str());
 if(range<0){server.send(400,"text/plain","INVALID RANGE");return;}
 powerStatsPoll(true);const uint64_t now=powerStats.elapsed,span=mp_power_web::window(unsigned(range));
 auto sum=powerHistory.summarize(now,span);
 String graph;if(!graph.reserve(64+powerHistory.count()*25U)){server.send(503,"text/plain","LOW MEMORY");return;}
 bool previous=false;mp_power_history::Point last{};
 for(unsigned i=0;i<powerHistory.count();i++){
  const auto& p=powerHistory.at(i);int x,y;
  if(!mp_power_web::coordinates(p,now,span,x,y)){previous=false;continue;}
  char segment[32];int n;
  if(previous&&mp_power_history::link(last,p))n=snprintf(segment,sizeof(segment),"L%d %d ",x,y);
  else n=snprintf(segment,sizeof(segment),"M%d %d l0.1 0 ",x,y);
  if(n<0||size_t(n)>=sizeof(segment)||!graph.concat(segment)){server.send(503,"text/plain","LOW MEMORY");return;}
  previous=true;last=p;
 }
 String h;if(!h.reserve(5500+graph.length())){server.send(503,"text/plain","LOW MEMORY");return;}
 h="<!doctype html><html lang='"+String(globalLang()==UiLang::PL?"pl":"en")+"'><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>MultiPanel POWER</title><style>body{font:16px system-ui;max-width:780px;margin:20px auto;padding:12px;color:#222}a{margin-right:12px}table{border-collapse:collapse;width:100%}td,th{padding:8px;border-bottom:1px solid #ccc;text-align:left}svg{width:100%;height:auto}p{line-height:1.5}</style><h1>MultiPanel POWER</h1>";
 h+="<p><a href='/'>SETUP</a><a href='/power?h="+String(range==0?1:range==1?6:range==2?24:168)+"'>"+webTr("Refresh","Odśwież")+"</a><a href='/power.csv'>CSV</a></p>";
 h+="<h2>"+String(webTr("Voltage history","Historia napięcia"))+"</h2><p><a href='/power?h=1'>1 h</a><a href='/power?h=6'>6 h</a><a href='/power?h=24'>24 h</a><a href='/power?h=168'>7 d</a></p>";
 h+="<svg viewBox='0 0 664 220' role='img' aria-label='Voltage history'><rect x='48' y='12' width='600' height='180' fill='none' stroke='#888'/>";
 for(int mv=2500;mv<=4500;mv+=500){int y=12+(4500-mv)*180/2000;
  h+="<text x='4' y='"+String(y+4)+"' font-size='12'>"+String(mv/1000.0f,1)+" V</text><path d='M48 "+String(y)+"H648' stroke='#ccc' stroke-dasharray='3 4'/>";
 }
 h+="<path d='";if(!h.concat(graph)){server.send(503,"text/plain","LOW MEMORY");return;}
 h+="' fill='none' stroke='#222' stroke-width='2' stroke-linecap='round'/><text x='48' y='210' font-size='12'>-"+String(range==0?"1 h":range==1?"6 h":range==2?"24 h":"7 d")+"</text><text x='648' y='210' font-size='12' text-anchor='end'>0</text></svg>";
 if(sum.count)h+="<p>MIN "+String(sum.min)+" mV | MAX "+String(sum.max)+" mV | DELTA "+String(int(sum.last)-int(sum.first))+" mV | N="+String(sum.count)+"</p>";
 else h+="<p>"+String(webTr("No valid samples in this window.","Brak poprawnych próbek w tym okresie."))+"</p>";
 h+="<p>"+String(webTr("RAM session history, sampled about every 15 minutes outside Reader ECO. Gaps are not interpolated. No current or runtime estimate.","Historia sesji w RAM, próbki co około 15 minut poza Reader ECO. Luki nie są uzupełniane. Brak pomiaru prądu i szacunku autonomii."))+"</p>";
 h+="<h2>"+String(webTr("Session activity","Aktywność sesji"))+"</h2><table><thead><tr><th>"+webTr("Counter","Licznik")+"</th><th>h:mm:ss</th></tr></thead><tbody>";
 const char* names[]={webTr("Session","Sesja"),webTr("Wi-Fi active","Wi-Fi aktywne"),webTr("BT active","BT aktywny"),webTr("Both RF off","Oba RF wyłączone"),webTr("Reader","Czytnik"),"Reader ECO",webTr("Sleep trial","Próba snu"),webTr("Unobserved","Nieobserwowane")};
 const uint64_t vals[]={powerStats.elapsed,powerStats.wifi,powerStats.bt,powerStats.rfOff,powerStats.reader,powerStats.eco,powerStats.trial,powerStats.unknown};
 for(unsigned i=0;i<8;i++)h+="<tr><td>"+String(names[i])+"</td><td>"+powerDuration(vals[i])+"</td></tr>";
 h+="</tbody></table><p>"+String(webTr("Sampled times; categories overlap. Sleep trial is not actual sleep. No automatic refresh.","Czasy próbkowane; kategorie nakładają się. Próba snu nie jest rzeczywistym snem. Brak automatycznego odświeżania."))+"</p></html>";
 powerWebHeaders();server.send(200,"text/html; charset=utf-8",h);
}
static Rect powerTab(unsigned i){int step=(W-48)/4;return {24+int(i)*step,140,step-10,38};}
static Rect powerProfileButton(unsigned i){return {44,205+int(i)*66,220,46};}
static mp_power::Profile powerProfile(){return mp_power::profileOf(mp_power::Policy(wifiAllowed,btAllowed,readerEco));}
static const char* powerProfileName(){
 switch(powerProfile()){
  case mp_power::Profile::Normal:return "NORMAL";
  case mp_power::Profile::Offline:return "OFFLINE";
  case mp_power::Profile::ReaderEco:return "READER ECO";
  default:return uiLang==UiLang::PL?"WLASNY":"CUSTOM";
 }
}
static void powerProfilesScreen(){
 auto pl=[](const char* en,const char* local){return uiLang==UiLang::PL?local:en;};
 const char* names[]={"NORMAL","OFFLINE","READER ECO"};
 const char* desc[]={pl("Wi-Fi ON; BT disabled","Wi-Fi WL.; BT wylaczony"),pl("Both radios disabled; normal reader","Oba radia wyl.; zwykly czytnik"),pl("Both radios disabled; reduced reader activity","Oba radia wyl.; oszczedny czytnik")};
 for(unsigned i=0;i<3;i++){
  Rect b=powerProfileButton(i);button(b,names[i]);
  if(powerProfile()==mp_power::Profile(i))M5.Display.drawRect(b.x-3,b.y-3,b.w+6,b.h+6,TFT_BLACK);
  textAt(desc[i],290,b.y+12,2);
 }
 textAt(String(pl("Saved profile: ","Zapisany profil: "))+powerProfileName(),44,410,2);
 if(radioSettingsError||wifiApplyError)textAt(pl("ERROR - check NETWORK","BLAD - sprawdz SIEC"),44,440,2);
 else textAt(pl("Independent switches in NETWORK","Niezalezne przelaczniki w SIECI"),44,440,2);
}
static Rect powerWindowButton(unsigned i){return {44+int(i)*125,190,115,34};}
static void powerHistoryScreen(){
 const char* labels[]={"1 h","6 h","24 h","7 d"};
 for(unsigned i=0;i<4;i++){Rect b=powerWindowButton(i);button(b,labels[i]);if(i==powerHistoryWindow)M5.Display.drawRect(b.x-3,b.y-3,b.w+6,b.h+6,TFT_BLACK);}
 const uint64_t now=powerStats.elapsed,window=powerWindows[powerHistoryWindow];
 auto sum=powerHistory.summarize(now,window);
 const int x=110,y=244,w=W-160,h=144;
 const int low=2500,high=4500;
 M5.Display.drawRect(x,y,w+1,h+1,TFT_BLACK);
 for(int mv=2500;mv<=4500;mv+=500){
  int py=y+(high-mv)*h/(high-low);
  textAt(String(mv/1000.0f,1),44,py-7,1);
  if(mv!=low&&mv!=high)for(int px=x+4;px<x+w;px+=12)M5.Display.drawFastHLine(px,py,4,TFT_BLACK);
 }
 bool previous=false;mp_power_history::Point last{};int lx=0,ly=0;
 for(unsigned i=0;i<powerHistory.count();i++){
  const auto& p=powerHistory.at(i);
  if(p.ms>now||now-p.ms>window)continue;
  if(p.mv<0){previous=false;continue;}
  int px=x+w-int((now-p.ms)*uint64_t(w)/window),py=y+(high-p.mv)*h/(high-low);
  if(previous&&mp_power_history::link(last,p))M5.Display.drawLine(lx,ly,px,py,TFT_BLACK);
  M5.Display.fillCircle(px,py,2,TFT_BLACK);previous=true;last=p;lx=px;ly=py;
 }
 textAt(String("-")+labels[powerHistoryWindow],x,y+h+8,1);textAt("0",x+w-10,y+h+8,1);
 if(sum.count){
  textAt(String("MIN ")+sum.min+" | MAX "+sum.max+" | DELTA "+(int(sum.last)-int(sum.first))+" mV | N="+sum.count,44,414,2);
 }else textAt(uiLang==UiLang::PL?"BRAK POMIAROW":"NO SAMPLES",44,414,2);
 textAt(uiLang==UiLang::PL?"RAM / SESJA | USB: MP POWER CSV":"RAM / SESSION | USB: MP POWER CSV",44,448,1);
}
static void powerScreen(){
 powerStatsPoll(true);
 auto pl=[](const char* en,const char* local){return uiLang==UiLang::PL?local:en;};
 button(powerTab(0),pl("BATTERY","AKUMULATOR"));button(powerTab(1),pl("ACTIVITY","AKTYWNOSC"));button(powerTab(2),pl("HISTORY","HISTORIA"));button(powerTab(3),pl("PROFILES","PROFILE"));
 if(powerSelectedTab==3){powerProfilesScreen();return;}
 if(powerSelectedTab==2){powerHistoryScreen();return;}
 if(powerSelectedTab==0){
  int mv=M5.Power.getBatteryVoltage(),pct=M5.Power.getBatteryLevel();
  bool v=mp_power_stats::validVoltage(mv),p=mp_power_stats::validLevel(pct,mv);
  textAt(String(pl("Voltage: ","Napiecie: "))+(v?String(mv/1000.0f,3)+" V":"N/A"),44,205,3);
  textAt(String(pl("Level (est.): ","Poziom (szac.): "))+(p?String(pct)+"%":"N/A"),44,250,2);
  M5.Display.drawRoundRect(44,280,W-88,40,5,TFT_BLACK);
  if(p&&pct>0)M5.Display.fillRect(49,285,(W-98)*pct/100,30,TFT_BLACK);
  textAt(String(pl("Session: ","Sesja: "))+powerDuration(powerStats.elapsed),44,340,2);
  textAt(pl("Current / charging / runtime: N/A","Prad / ladowanie / autonomia: N/A"),44,385,2);
  textAt(pl("REFRESH for new reading","ODSWIEZ, aby wykonac pomiar"),44,435,2);
 }else{
  const char* names[]={pl("Wi-Fi active","Wi-Fi aktywne"),pl("BT active","BT aktywny"),pl("Both RF off","Oba RF wyl."),pl("Reader","Czytnik"),"Reader ECO",pl("Sleep trial","Proba snu"),pl("Unobserved","Nieobserwowane")};
  uint64_t times[]={powerStats.wifi,powerStats.bt,powerStats.rfOff,powerStats.reader,powerStats.eco,powerStats.trial,powerStats.unknown};
  for(unsigned i=0;i<7;i++){int y=195+int(i/2)*50,x=44+int(i%2)*(W/2-20);
   textAt(names[i],x,y,2);textAt(powerDuration(times[i]),x+235,y,2);}
  textAt(pl("Sampled times; session only, categories overlap.","Czasy probkowane; tylko sesja, kategorie nakladaja sie."),44,435,2);
 }
}
static void readerHeader(){
 if(!readerPortrait){drawHeader();if(readerEcoActive())drawClockField("READER ECO");return;}
 auto& d=M5.Display;d.fillRect(0,0,W,72,TFT_BLACK);
 textAt("MULTIPANEL",20,8,3,TFT_WHITE,TFT_BLACK);
 textAt(String(tr("BAT "))+battery(),W-150,12,2,TFT_WHITE,TFT_BLACK);
 String label=readerEcoActive()?String("READER ECO"):panelClockLabel();textAt(label,20,42,2,TFT_WHITE,TFT_BLACK);panelClockShown=label;
 readerTocLabel(viewTr(connected?"Wi-Fi: ON":"Wi-Fi: OFF"),W-170,39,166,28,true,TFT_WHITE);
}
static void readerClockPoll(){
 if(readerEcoActive())return;
 if(!readerPortrait){panelClockPoll();return;}
 uint32_t now=millis();if(now-panelClockLastPoll<1000UL)return;panelClockLastPoll=now;
 String label=panelClockLabel();if(label==panelClockShown)return;
 auto& d=M5.Display;d.startWrite();d.fillRect(16,40,240,24,TFT_BLACK);textAt(label,20,42,2,TFT_WHITE,TFT_BLACK);d.endWrite();panelClockShown=label;
}
static void readerFooter(){
 M5.Display.drawFastHLine(10,H-50,W-20,TFT_BLACK);
 viewButton(readerExitButton(),"HOME");
 viewButton(readerOrientationButton(),readerPortrait?"LANDSCAPE":"PORTRAIT");
 if(!readerSettings&&!readerNavMode)viewButton(readerReloadButton(),"REFRESH");
}

static void filesScreen(){
 if(faScreen())return;
 auto& d=M5.Display;
 textAt(tr("FILES"),24,82,3);textAt(storageMounted?storageMiB(storageFree())+" MiB FREE":"SD OFFLINE",650,88,2);
 textAt(filesShort(filesPath,70),24,104,1);
 if(filesDetail){
  textAt(tr("FILE INFO"),24,150,3);
  String name=filesShort(filesSelected.name,120);
  textAt(name.substring(0,70),24,200,2);if(name.length()>70)textAt(name.substring(70),24,224,2);
  infoRow(260,tr("Type"),filesKind(filesSelected)+" / "+filesExt(filesSelected.name));
  infoRow(315,tr("Bytes"),String(filesSelected.bytes));
  if(galleryFormat(filesSelected.name)||readerSupported(filesSelected.name))button(galleryOpenButton(),tr("OPEN"));
  else textAt(tr("Opening in viewer: planned"),44,380,2);
  if(faAllowed(sdJoin(filesPath,filesSelected.name)))button({240,420,210,36},tr("MANAGE"));
  button(filesDetailBack(),tr("BACK"));return;
 }
 if(filesPath!="/"&&storageMounted)button(filesUp(),tr("UP"));
 const char* sorts[]={tr("NAME"),tr("TYPE"),tr("SIZE")};
 String sort=String(tr("SORT"))+": "+sorts[filesSort];if(storageMounted)button(filesSortButton(),sort.c_str());
 if(filesPrev)button(filesBackPage(),tr("PREV"));if(filesMore)button(filesNextPage(),tr("NEXT"));
 if(faCanCreate()){button(faNew(),tr("NEW"));button(faManage(),faMode==1?"*":tr("EDIT"));}
 if(filesStatus.length()){textAt(tr(filesStatus.c_str()),24,190,3);return;}
 if(!filesCount)textAt(tr("Empty directory"),24,190,3);
 for(unsigned i=0;i<filesCount;i++){
  const auto& e=filesEntries[i];Rect r=filesRow(i);
  if(e.folder){d.drawRect(r.x+8,r.y+14,30,22,TFT_BLACK);d.drawRect(r.x+8,r.y+8,14,6,TFT_BLACK);}
  else{d.drawRect(r.x+12,r.y+7,21,30,TFT_BLACK);d.drawFastHLine(r.x+16,r.y+25,13,TFT_BLACK);}
  textAt(filesShort(e.name,49),r.x+52,r.y+10,2);
  textAt(filesKind(e),r.x+660,r.y+10,2);
  textAt(e.folder?String("-"):String(e.bytes)+" B",r.x+760,r.y+10,2);
  d.drawFastHLine(r.x,r.y+r.h,r.w,TFT_BLACK);
 }
 String stats=String(tr("FILES"))+": "+String(filesTotalFiles)+" | "+tr("FOLDERS")+": "+String(filesTotalDirs)+" | "+tr("TOTAL")+": "+filesTotalLabel();
 if(filesStatsPartial)stats=">= "+stats;
 textAt(stats,24,453,2);
 if(filesLimited)textAt(tr("SCAN LIMITED: 512 entries / invalid names"),24,477,1);
}
static bool filesTouch(int x,int y){
 if(faMode>=2)return faTouch(x,y);
 if(filesDetail){if(readerSupported(filesSelected.name)&&galleryOpenButton().contains(x,y)){readerOpen(sdJoin(filesPath,filesSelected.name));return true;}if(galleryFormat(filesSelected.name)&&galleryOpenButton().contains(x,y)){galleryOpen(sdJoin(filesPath,filesSelected.name));return true;}if(filesDetailBack().contains(x,y)){filesDetail=false;return true;}if(Rect{240,420,210,36}.contains(x,y)&&faAllowed(sdJoin(filesPath,filesSelected.name))){faSource=sdJoin(filesPath,filesSelected.name);faFolder=false;faSize=filesSelected.bytes;filesDetail=false;faEpoch=sdAdminEpoch;faMode=2;return true;}return false;}
 if(!storageMounted)return false;
 if(faCanCreate()&&faNew().contains(x,y)){faBegin(1,"",true,0);return true;}
 if(faCanCreate()&&faManage().contains(x,y)){faMode=faMode==1?0:1;return true;}
 if(filesUp().contains(x,y)&&filesPath!="/"){filesPath=sdParent(filesPath);filesReset();return true;}
 if(filesSortButton().contains(x,y)){filesSort=(filesSort+1)%3;filesReset();return true;}
 if(filesBackPage().contains(x,y)&&filesPrev&&filesCount){filesAnchor=filesEntries[0];filesDirection=-1;filesDirty=true;return true;}
 if(filesNextPage().contains(x,y)&&filesMore&&filesCount){filesAnchor=filesEntries[filesCount-1];filesDirection=1;filesDirty=true;return true;}
 for(unsigned i=0;i<filesCount;i++)if(filesRow(i).contains(x,y)){
  String path=sdJoin(filesPath,filesEntries[i].name);
  // Revalidate a displayed entry before following it; external clients may
  // have renamed it since the last directory scan.
  File f=SD.open(path,FILE_READ);
  if(!f||f.isDirectory()!=filesEntries[i].folder){f.close();filesReset();return true;}
  if(faMode==1){faFolder=f.isDirectory();faSize=f.size();f.close();faSource=path;if(!faAllowed(path)){faFinish("PROTECTED_OR_INVALID");return true;}faEpoch=sdAdminEpoch;faMode=2;return true;}
  if(f.isDirectory()){f.close();filesPath=path;filesReset();}
  else{filesSelected=filesEntries[i];filesSelected.bytes=f.size();f.close();filesDetail=true;}
  return true;
 }
 return false;
}

static uint8_t radarMode=0;
static char selectedCall[16]={};
static uint32_t radarDrawAt=0, radarRevision=0;
static bool radarOnline=false;
static AprsStation displayed[24];
static int shownSlots[24],shownCount=0, listStart=0;
static Rect radarTab(int i){return {24+150*i,82,140,34};}
static Rect radarNext(){return {790,82,145,34};}
static bool fresh(const AprsStation& p){return aprsFresh(p);}
static String metric(float v,const char* unit,int digits=0){return isfinite(v)?String(v,digits)+unit:"--";}
static const char* stationKind(const AprsStation& p){
 if(p.table!='/')return tr("OTHER");
 switch(p.symbol){case '>':return tr("CAR");case 'b':return tr("BIKE");case '[':return tr("RUN");case 'j':return tr("JOG");case 'k':return tr("TRUCK");case 'v':return tr("VAN");default:return tr("OTHER");}
}
static void stationIcon(const AprsStation& p,int x,int y){
 auto& d=M5.Display;
 if(p.table=='/'&&p.symbol=='>'){d.drawRoundRect(x-9,y-5,18,10,2,TFT_BLACK);d.drawLine(x-5,y-5,x-2,y-10,TFT_BLACK);d.drawLine(x-2,y-10,x+4,y-10,TFT_BLACK);d.drawLine(x+4,y-10,x+7,y-5,TFT_BLACK);d.fillCircle(x-5,y+6,2,TFT_BLACK);d.fillCircle(x+5,y+6,2,TFT_BLACK);}
 else if(p.table=='/'&&p.symbol=='b'){d.drawCircle(x-6,y+4,4,TFT_BLACK);d.drawCircle(x+6,y+4,4,TFT_BLACK);d.drawLine(x-6,y+4,x,y-4,TFT_BLACK);d.drawLine(x,y-4,x+6,y+4,TFT_BLACK);d.drawLine(x-6,y+4,x+6,y+4,TFT_BLACK);}
 else if(p.table=='/'&&(p.symbol=='['||p.symbol=='j')){d.fillCircle(x,y-8,2,TFT_BLACK);d.drawLine(x,y-5,x-2,y+1,TFT_BLACK);d.drawLine(x-2,y+1,x-7,y+7,TFT_BLACK);d.drawLine(x-2,y+1,x+5,y+7,TFT_BLACK);d.drawLine(x,y-5,x+6,y-1,TFT_BLACK);}
 else d.fillCircle(x,y,4,TFT_BLACK);
}
static void radarScreen(){
 auto& d=M5.Display;radarDrawAt=millis();radarRevision=aprsRevision.load();radarOnline=aprsOnline.load();aprsSnapshot(displayed);
 shownCount=0;
 for(int i=3;i<24;i++)if(fresh(displayed[i]))shownSlots[shownCount++]=i;
 // Include watched stations inside the local radius, without duplicating calls.
 for(int i=0;i<3;i++)if(fresh(displayed[i])&&displayed[i].km<=aprsRadius&& (aprsAll||aprsMobile(displayed[i].symbol)))shownSlots[shownCount++]=i;
 for(int i=0;i<shownCount;i++)for(int j=i+1;j<shownCount;j++)if(displayed[shownSlots[j]].km<displayed[shownSlots[i]].km){int v=shownSlots[i];shownSlots[i]=shownSlots[j];shownSlots[j]=v;}
 if(listStart>=shownCount)listStart=0;
 const char* tabs[]={tr("RADAR"),tr("TRACKERS"),tr("STATIONS")};
 for(int i=0;i<3;i++){Rect r=radarTab(i);if(radarMode==i)button(r,tabs[i]);else{d.drawRoundRect(r.x,r.y,r.w,r.h,6,TFT_BLACK);textAt(tabs[i],r.x+10,r.y+9,2);}}
 textAt(aprsOnline.load()?tr("APRS-IS LIVE"):tr("APRS OFFLINE"),490,90,2);
 if(radarMode==2)button(radarNext(),tr("NEXT"));
 if(!ssid.length()){textAt(tr("Configure Wi-Fi in SYSTEM > SETUP"),35,125,2);}
 else if(!aprsCall.length()){textAt(tr("Set APRS login in SYSTEM > SETUP"),35,125,2);}
 else textAt(String(aprsRadius,0)+" km | "+String(shownCount)+tr(" local | age <= 30 min"),35,125,2);
 AprsCounters counts=aprsCounters();
 textAt("RX "+String(counts.rx)+" POS "+String(counts.pos)+" OK "+String(counts.ok)+" FIL "+String(counts.fil),520,125,2);
 textAt("API "+String(aprsHistoryStatus.load())+" / "+String(aprsHistoryCount.load())+" | SD "+String(cacheSaved),520,144,2);
 if(radarMode==0){
   const int cx=238,cy=317,rr=146;
   for(int r=rr/3;r<=rr;r+=rr/3)d.drawCircle(cx,cy,r,TFT_BLACK);
   d.drawFastHLine(cx-rr,cy,2*rr,TFT_BLACK);d.drawFastVLine(cx,cy-rr,2*rr,TFT_BLACK);
   textAt("N",cx-5,153,2);textAt("S",cx-5,469,2);textAt(tr("W"),cx-rr-19,cy-7,2);textAt(tr("E"),cx+rr+8,cy-7,2);
   d.fillCircle(cx,cy,4,TFT_BLACK);
   for(int j=0;j<shownCount;j++){const auto& p=displayed[shownSlots[j]];float a=p.bearing*DEG_TO_RAD, r=rr*min(1.0f,p.km/aprsRadius);stationIcon(p,cx+int(r*sinf(a)),cy-int(r*cosf(a)));}
   textAt(tr("NEAREST STATIONS"),435,170,3);
   if(!shownCount)textAt(aprsOnline.load()?tr("No fresh local stations"):tr("Awaiting connection"),435,205,2);
   for(int j=0;j<min(shownCount,6);j++){auto& p=displayed[shownSlots[j]];int y=199+j*43;stationIcon(p,447,y+10);textAt(String(p.call)+(p.restored?" [SD]":p.history?" [H]":""),470,y,2);textAt(metric(p.km," km",1),670,y,2);textAt(metric(p.bearing," deg"),800,y,2);d.drawFastHLine(435,y+29,495,TFT_BLACK);}
 }else if(radarMode==1){
   for(int i=0;i<3;i++){int y=161+i*100;auto& p=displayed[i];d.drawRoundRect(26,y,908,88,8,TFT_BLACK);textAt(aprsWatch[i].length()?aprsWatch[i]:tr("Not set"),48,y+12,3);
     if(fresh(p)){if(p.restored||p.history)textAt(p.restored?"[SD]":"[H]",310,y+15,2);stationIcon(p,355,y+24);textAt(stationKind(p),380,y+15,2);textAt(metric(p.km," km",1)+" / "+metric(p.bearing," deg"),550,y+15,2);textAt(String(tr("Speed "))+metric(p.speed," km/h",1)+tr("  Age ")+String(aprsAge(p)/60000)+" min",48,y+49,2);}
     else textAt(tr("Waiting for fresh position"),48,y+49,2);
   }
 }else if(radarMode==2){
   if(!shownCount)textAt(tr("No fresh local stations"),35,180,3);
   for(int j=0;j<6&&listStart+j<shownCount;j++){auto& p=displayed[shownSlots[listStart+j]];int y=161+j*52;stationIcon(p,45,y+14);textAt(String(p.call)+(p.restored?" [SD]":p.history?" [H]":""),72,y+5,2);textAt(stationKind(p),310,y+10,2);textAt(metric(p.km," km",1),480,y+10,2);textAt(metric(p.bearing," deg"),630,y+10,2);textAt(metric(p.speed," km/h",1),770,y+10,2);d.drawFastHLine(24,y+43,910,TFT_BLACK);}
 }else{
   AprsStation* p=nullptr;for(auto& q:displayed)if(fresh(q)&&!strcmp(q.call,selectedCall)){p=&q;break;}
   if(!p){textAt(tr("Position expired / no fresh data"),35,180,3);}
   else {textAt(String(p->call)+(p->restored?" [SD]":p->history?" [H]":""),35,162,4);textAt(stationKind(*p),390,174,2);infoRow(220,tr("Distance / bearing"),metric(p->km," km",1)+" / "+metric(p->bearing," deg"));infoRow(275,tr("Speed / course"),metric(p->speed," km/h",1)+" / "+metric(p->course," deg"));infoRow(330,tr("Altitude / age"),metric(p->altitude," m")+" / "+String(aprsAge(*p)/60000)+" min");infoRow(385,tr("Position"),String(p->lat,5)+", "+String(p->lon,5));}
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

static const char* sensorTr(const char* en,const char* pl){return uiLang==UiLang::PL?pl:en;}
static bool sensorGraph=false;
static Rect sensorTab(int i){return {W-320+i*148,96,140,34};}
static String sensorValue(float v,const char* u,int decimals=1){return isfinite(v)?String(v,decimals)+u:"--";}
static void sensorPlot(int x,int y,int w,int h,bool humidity){
 auto& d=M5.Display;uint32_t now=millis();
 auto s=mp_sensor::stats(sensorHistory,now,sensorCorrection,humidity);
 d.drawRoundRect(x,y,w,h,8,TFT_BLACK);
 textAt(humidity?sensorTr("HUMIDITY %","WILGOTNOSC %"):sensorTr("TEMPERATURE C","TEMPERATURA C"),x+12,y+12,2);
 if(!s.count){textAt(sensorTr("No history yet","Brak historii"),x+12,y+70,2);return;}
 textAt("MIN "+String(s.lo,1)+"  AVG "+String(s.mean,1)+"  MAX "+String(s.hi,1),x+12,y+39,1);
 const int gx=x+60,gy=y+76,gw=w-76,gh=h-116;
 float lo=s.lo,hi=s.hi;
 if(hi-lo<1){float center=(hi+lo)/2;lo=center-0.5f;hi=center+0.5f;}
 textAt(String(hi,1),x+8,gy,1);textAt(String(lo,1),x+8,gy+gh-8,1);
 d.drawRect(gx,gy,gw,gh,TFT_BLACK);
 int px=0,py=0;uint32_t previous=0;bool have=false;
 for(unsigned i=0;i<sensorHistory.count;i++){
  const auto& p=sensorHistory.get(i);uint32_t age=now-p.at;if(age>3600000UL)continue;
  auto v=mp_sensor::calculate(p.temp,p.humidity,sensorCorrection);float n=humidity?v.humidity:v.temp;if(!isfinite(n))continue;
  int xx=gx+1+int((gw-3)*(1.0f-age/3600000.0f));
  int yy=gy+1+int((gh-3)*(1.0f-(n-lo)/(hi-lo)));
  if(have&&uint32_t(p.at-previous)<=120000UL)d.drawLine(px,py,xx,yy,TFT_BLACK);
  d.fillCircle(xx,yy,2,TFT_BLACK);px=xx;py=yy;previous=p.at;have=true;
 }
 textAt("-60 min",gx,y+h-28,1);textAt(sensorTr("NOW","TERAZ"),gx+gw-45,y+h-28,1);
}
static void sensorScreen(){
 auto& d=M5.Display;
 glyph(4,28,90);textAt(sensorTr("SENSOR","CZUJNIKI"),92,97,4);
 textAt(sensorTr("Onboard SHT30 - ambient","Wbudowany SHT30 - otoczenie"),92,136,2);
 button(sensorTab(0),sensorTr("VALUES","POMIARY"));button(sensorTab(1),sensorTr("HISTORY","HISTORIA"));
 d.drawRect(sensorTab(sensorGraph?1:0).x-2,94,144,38,TFT_BLACK);
 if(sensorGraph){
  int w=(W-60)/2;sensorPlot(24,175,w,260,false);sensorPlot(24+w+12,175,w,260,true);
  textAt(sensorTr("Last 60 min while awake | RAM history","Ostatnie 60 min pracy | historia RAM"),44,450,2);return;
 }
 const int x=24,y=170,w=(W-60)/2,xx=x+w+12;
 auto v=mp_sensor::calculate(sensorLocal.valid?sensorLocal.temp:NAN,sensorLocal.valid?sensorLocal.humidity:NAN,sensorCorrection);
 d.drawRoundRect(x,y,w,125,10,TFT_BLACK);d.drawRoundRect(xx,y,w,125,10,TFT_BLACK);
 textAt(sensorTr("TEMPERATURE","TEMPERATURA"),x+20,y+12,2);
 textAt(sensorTr("HUMIDITY","WILGOTNOSC"),xx+20,y+12,2);
 textAt(sensorValue(v.temp," C"),x+20,y+48,5);
 textAt(sensorValue(v.humidity," %"),xx+20,y+48,5);
 const int cw=(W-72)/4;const char* labels[]={sensorTr("DEW POINT","PUNKT ROSY"),sensorTr("ABS. HUMIDITY","WILG. BEZWZGL."),"VPD",sensorTr("VAPOR PRESS.","CISN. PARY")};
 String vals[]={sensorValue(v.dew," C"),sensorValue(v.absolute," g/m3"),sensorValue(v.vpd," kPa",2),sensorValue(v.vapor," hPa")};
 for(int i=0;i<4;i++){int left=24+i*(cw+8);d.drawRoundRect(left,310,cw,100,8,TFT_BLACK);textAt(labels[i],left+8,322,1);textAt(vals[i],left+8,354,2);}
 String cal=String(sensorTr("Correction: ","Korekta: "))+String(sensorCorrection.temp,1)+" C / "+String(sensorCorrection.humidity,1)+" pp";
 textAt(cal,44,425,2);
 textAt(sensorTr("Every 60 s | Corrections in SETUP","Co 60 s | Korekty w USTAWIENIACH"),44,451,2);
}
static void meteoPausedScreen(){
 glyph(1,28,90);textAt("METEO",92,97,4);
 textAt(sensorTr("Development paused","Prace wstrzymane"),92,136,2);
 M5.Display.drawRoundRect(24,175,W-48,H-245,10,TFT_BLACK);
 textAt(sensorTr("Weather service paused","Pobieranie pogody wstrzymane"),44,205,3);
 textAt(sensorTr("Ambient readings: SENSOR","Pomiary otoczenia: CZUJNIKI"),44,265,2);
}

// Radio policy is persisted before applying it. BT ON means permitted on demand.
static bool applyWifiPolicy(){
 if(!wifiAllowed){
  aprsPause=true;aprsOnline=false;aprsRefresh=true;aprsGeneration.fetch_add(1);aprsRevision.fetch_add(1);
  if(serverStarted){server.stop();serverStarted=false;}
  WiFi.setAutoReconnect(false);
  if(WiFi.getMode()!=WIFI_OFF)WiFi.disconnect(false,false);
  bool ok=WiFi.mode(WIFI_OFF)&&WiFi.getMode()==WIFI_OFF;
  connected=false;return ok;
 }
 if(!WiFi.mode(WIFI_STA)){aprsPause=true;connected=false;return false;}
 WiFi.setAutoReconnect(true);
 if(ssid.length())WiFi.begin(ssid.c_str(),password.c_str());
 aprsPause=false;aprsRefresh=true;
 connected=WiFi.status()==WL_CONNECTED;return true;
}
static bool webRfPending=false;
static uint32_t webRfAt=0;
static mp_power::Policy webRfPolicy;
static void applySavedPowerPolicy(const mp_power::Policy& policy){
 ecoCpuBusy();radioSettingsError=false;readerEco=policy.eco;
 if(btAllowed!=policy.bt){btAllowed=policy.bt;if(!btAllowed)mp_bt::stop();}
 if(wifiAllowed!=policy.wifi||wifiApplyError){wifiAllowed=policy.wifi;wifiApplyError=!applyWifiPolicy();}
 Serial.printf("MP_RADIO_POLICY wifi=%u bt=%u wifi_mode=%d wifi_error=%d\n",unsigned(wifiAllowed),unsigned(btAllowed),int(WiFi.getMode()),int(wifiApplyError));
 Serial.printf("MP_READER_ECO=%u\n",unsigned(readerEco));
}
static void changePowerPolicy(const mp_power::Policy& policy){
 if(setupActive||rebootAt||usbPutActive||sdUploadSeen||webRfPending){radioSettingsError=true;return;}
 if(!radioSettingsSave(policy)){radioSettingsError=true;return;}
 applySavedPowerPolicy(policy);
}
static bool webControlReady(bool write){
 if(!powerWebReady())return false;
 if(setupActive||setupAP||webRfPending){server.send(503,"text/plain","Exit SETUP on device first");return false;}
 if(write&&(server.arg("nonce")!=setupNonce||!setupNonce.length())){server.send(403,"text/plain","Forbidden");return false;}
 return true;
}
static String webControlStart(const char* title){
 return String("<!doctype html><html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>")+title+"</title><style>body{font:16px system-ui;max-width:740px;margin:24px auto;padding:12px}label{display:block;margin:12px 0}button{padding:10px}img{max-width:100%;max-height:420px;object-fit:contain}p{overflow-wrap:anywhere}</style><h1>"+title+"</h1><p><a href='/'>SETUP</a> | <a href='/rf'>RF</a></p>";
}
static void webRfPage(){
 if(!webControlReady(false))return;
 auto current=mp_power::Policy(wifiAllowed,btAllowed,readerEco);
 String h=webControlStart("MultiPanel RF");
 h+="<p>Wi-Fi mode: "+String(int(WiFi.getMode()))+" | BT controller: "+String(int(esp_bt_controller_get_status()))+" | BT stack: "+String(int(esp_bluedroid_get_status()))+"</p>";
 if(radioSettingsError||wifiApplyError)h+="<p>ERROR / check NETWORK</p>";
 h+="<form method=post action='/rf'><input type=hidden name=nonce value='"+esc(setupNonce)+"'><input type=hidden name=expected value='"+String(current.encode())+"'>";
 const char* names[]={"OFFLINE: Wi-Fi OFF / BT OFF","NORMAL: Wi-Fi ON / BT OFF","CUSTOM: Wi-Fi OFF / BT allowed","CUSTOM: Wi-Fi ON / BT allowed","READER ECO: Wi-Fi OFF / BT OFF"};
 for(unsigned i=0;i<5;i++)h+="<label><input type=radio name=policy value='"+String(i)+"'"+(i==current.encode()?" checked":"")+"> "+names[i]+"</label>";
 h+="<p>"+String(webTr("Wi-Fi OFF disconnects this page. Re-enable locally on M5Paper.","Wyłączenie Wi-Fi odłączy tę stronę. Ponowne włączenie lokalnie na M5Paper."))+"</p><label><input type=checkbox name=confirm value=1> "+webTr("Confirm Wi-Fi disconnection","Potwierdzam rozłączenie Wi-Fi")+"</label><button>"+webTr("Apply","Zastosuj")+"</button></form></html>";
 powerWebHeaders();server.send(200,"text/html; charset=utf-8",h);
}
static void webRfSave(){
 if(!webControlReady(true))return;
 auto current=mp_power::Policy(wifiAllowed,btAllowed,readerEco);
 int expected=mp_web_control::parsePolicy(server.arg("expected").c_str()),desired=mp_web_control::parsePolicy(server.arg("policy").c_str());
 auto decision=mp_web_control::decide(expected,desired,current.encode(),server.arg("confirm")=="1");
 using D=mp_web_control::Decision;
 if(decision==D::Invalid){server.send(400,"text/plain","INVALID POLICY");return;}
 if(decision==D::Stale||decision==D::Confirm){server.send(409,"text/plain",decision==D::Stale?"STALE FORM - REFRESH":"CONFIRM WIFI DISCONNECTION");return;}
 if(decision==D::Unchanged){server.sendHeader("Location","/rf");server.send(303,"text/plain","");return;}
 auto policy=mp_power::Policy::decode(uint8_t(desired));
 if(!radioSettingsSave(policy)){radioSettingsError=true;server.send(500,"text/plain","NVS SAVE ERROR");return;}
 webRfPolicy=policy;webRfPending=true;
 powerWebHeaders();server.send(200,"text/html; charset=utf-8",policy.wifi?"<p>Saved. Applying RF policy.</p><a href='/rf'>RF</a>":"<p>Saved. Wi-Fi will disconnect. Re-enable locally on M5Paper.</p>");
 webRfAt=millis();
}
static bool webSaverImage(const String& path,bool decode){
 unsigned kind=galleryFormat(path);
 if(!storageMounted||!storageVerified||!sdPathValid(path)||sdAdminProtected(path)||sdTempName(path.substring(path.lastIndexOf('/')+1))||!kind)return false;
 File f=SD.open(path,FILE_READ);size_t n=f&&!f.isDirectory()?f.size():0;
 if(!n||n>galleryMaxBytes){f.close();return false;}
 uint8_t* data=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(!data){f.close();return false;}
 size_t at=0;while(at<n){size_t want=min(n-at,size_t(4096));if(f.read(data+at,want)!=want)break;at+=want;delay(1);}f.close();
 uint32_t w=0,h=0;bool ok=at==n&&galleryDimensions(data,n,kind,w,h);
 if(ok&&decode){
  M5Canvas image(&M5.Display);image.setPsram(true);image.setColorDepth(16);
  ok=bool(image.createSprite(w,h));
  if(ok){image.fillSprite(TFT_WHITE);if(kind==1)ok=image.drawJpg(data,n,0,0,w,h,0,0,1.0f,1.0f);
   else if(kind==2)ok=image.drawPng(data,n,0,0,w,h,0,0,1.0f,1.0f);
   else if(kind==3)ok=image.drawBmp(data,n,0,0,w,h,0,0,1.0f,1.0f);
   else if(kind==4)ok=image.drawQoi(data,n,0,0,w,h,0,0,1.0f,1.0f);}
 }
 free(data);return ok;
}
static void webSaverPage(){
 if(!webControlReady(false))return;
 String path=server.arg("p");
 if(!path.length()&&saverRecord.startsWith("C/"))path=saverRecord.substring(1);
 bool available=path.length()&&webSaverImage(path,false);
 String h=webControlStart("MultiPanel SCREENSAVER");
 String selected=saverRecord=="L"?String("LAST SCREEN"):saverRecord=="B"?String("BUILTIN"):saverRecord.substring(1);
 h+="<p>"+String(webTr("Current setting: ","Aktualne ustawienie: "))+esc(selected)+"</p>";
 h+="<p><a href='/files?p=/multipanel/images'>"+String(webTr("Browse / upload images","Przeglądaj / prześlij obrazy"))+"</a> | <a href='/files'>SD</a></p>";
 if(path.length()){h+="<p>"+esc(path)+" | "+(available?"HEADER OK":"UNAVAILABLE")+"</p>";if(available&&galleryFormat(path)!=4)h+="<img alt='Preview' src='/saver-image?p="+sdUrl(path)+"'>";}
 h+="<form method=post action='/saver'><input type=hidden name=nonce value='"+esc(setupNonce)+"'><input type=hidden name=expected value='"+esc(saverRecord)+"'><input type=hidden name=epoch value='"+String(sdAdminEpoch)+"'><input type=hidden name=p value='"+esc(path)+"'>";
 h+="<label><input type=radio name=mode value=L required> "+String(webTr("Last screen","Ostatni ekran"))+"</label><label><input type=radio name=mode value=B> "+webTr("Built-in","Wbudowany")+"</label>";
 if(available)h+="<label><input type=radio name=mode value=C> "+String(webTr("Select this image","Wybierz ten obraz"))+"</label>";
 h+="<button>"+String(webTr("Save","Zapisz"))+"</button></form><p>"+webTr("Reader sleep uses the current book cover independently.","Uśpienie czytnika niezależnie używa okładki książki.")+"</p></html>";
 server.sendHeader("Cache-Control","no-store");server.sendHeader("X-Content-Type-Options","nosniff");server.sendHeader("Content-Security-Policy","default-src 'none'; img-src 'self'; style-src 'unsafe-inline'; frame-ancestors 'none'; form-action 'self'; base-uri 'none'");server.send(200,"text/html; charset=utf-8",h);
}
static void webSaverImageGet(){
 if(!webControlReady(false))return;
 String path=server.arg("p");unsigned kind=galleryFormat(path);
 if(kind<1||kind>3||!webSaverImage(path,false)){server.send(404,"text/plain","IMAGE UNAVAILABLE");return;}
 File f=SD.open(path,FILE_READ);if(!f||f.isDirectory()||f.size()>galleryMaxBytes){f.close();server.send(404,"text/plain","IMAGE UNAVAILABLE");return;}
 powerWebHeaders();server.streamFile(f,kind==1?"image/jpeg":kind==2?"image/png":"image/bmp");f.close();
}
static void webSaverSave(){
 if(!webControlReady(true))return;
 if(server.arg("expected")!=saverRecord||server.arg("epoch")!=String(sdAdminEpoch)){server.send(409,"text/plain","STALE FORM - REFRESH");return;}
 String mode=server.arg("mode"),record=mode;
 if(mode=="C"){String path=server.arg("p");record="C"+path;
  if(!saverValid(record)||!webSaverImage(path,true)){server.send(422,"text/plain","IMAGE INVALID OR MEMORY UNAVAILABLE");return;}
 }else if(mode!="L"&&mode!="B"){server.send(400,"text/plain","INVALID MODE");return;}
 if(record!=saverRecord&&!saverStore(record)){server.send(500,"text/plain","SAVE ERROR");return;}
 saverMessage="OK";if(page==3||page==galleryPage)localeRedraw=true;
 server.sendHeader("Location","/saver");server.send(303,"text/plain","");
}
static void changeRadioPolicy(bool wifi,bool bt){changePowerPolicy(mp_power::Policy(wifiAllowed,btAllowed,readerEco).radios(wifi,bt));}
static bool networkBt=false;
static unsigned btOffset=0;
static uint32_t btUiRevision=0;
static mp_bt::Snapshot btView;
static const char* btTr(const char* en,const char* pl){return uiLang==UiLang::PL?pl:en;}
static Rect networkBtButton(){return {W-260,96,220,38};}
static Rect wifiPowerButton(){return {W-510,96,240,38};}
static Rect ecoPowerButton(){return {W-510,140,240,38};}
static Rect btPowerButton(){return {W-260,140,220,38};}
static const char* btPolicyLabel(){return btAllowed?btTr("BT: DISABLE","BT: WYLACZ"):btTr("BT: ENABLE","BT: WLACZ");}
static const char* wifiPolicyLabel(){return wifiApplyError?(wifiAllowed?btTr("Wi-Fi: RETRY ON","Wi-Fi: PONOW WL."):btTr("Wi-Fi: RETRY OFF","Wi-Fi: PONOW WYL.")):wifiAllowed?btTr("Wi-Fi: OFF","Wi-Fi: WYLACZ"):btTr("Wi-Fi: ON","Wi-Fi: WLACZ");}
static const char* btActualLabel(){
 if(esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_IDLE&&esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_UNINITIALIZED)return btTr("RF OFF","RADIO WYL.");
 return btTr("RF ACTIVE / START-STOP","RADIO AKTYWNE / ZMIANA");
}
static Rect btButton(unsigned i){return {24+int(i)*225,132,210,40};}
static Rect btPager(unsigned i){return {24+int(i)*230,410,218,36};}
static void saverPanelScreen(){
 textAt(btTr("NETWORK / SCREENSAVER","SIEC / WYGASZACZ"),24,87,3);
 button(saverPanelButton(),btTr("BACK","WSTECZ"));
 button(pocketPanelTestButton(),btTr("TEST SLEEP","TEST SNU"));
 button(saverModeButton(0),btTr("LAST SCREEN","OSTATNI EKRAN"));
 button(saverModeButton(1),btTr("BUILTIN","WBUDOWANY"));
 button(saverModeButton(2),btTr("PREVIEW","PODGLAD"));
 textAt(btTr("Select custom image in GALLERY.","Wybierz wlasny obraz w GALERII."),24,195,2);
 textAt(saverRecord=="L"?btTr("LAST SCREEN","OSTATNI EKRAN"):saverRecord=="B"?btTr("BUILTIN","WBUDOWANY"):btTr("CUSTOM","WLASNY"),24,310,2);
 if(saverRecord.startsWith("C/"))readerTocLabel(saverRecord.substring(1).c_str(),24,340,W-48,28,true);
 textAt(saverMessage,24,390,2);
 textAt(btTr("Preview only; no power-off.","Tylko podglad; bez wylaczania."),24,435,2);
}
static void btScreen(){
 mp_bt::copy(btView);btUiRevision=btView.revision;
 textAt("NETWORK / BLUETOOTH",24,87,3);
 button(networkBtButton(),"Wi-Fi");
 button(btPowerButton(),btPolicyLabel());
 if(btAllowed){button(btButton(0),btTr("SCAN BLE","SKANUJ BLE"));button(btButton(1),btTr("SCAN CLASSIC","SKANUJ CLASSIC"));}
 else textAt(btTr("BT disabled","BT wylaczony"),24,145,2);
 button(btButton(2),btTr("STOP / OFF","STOP / WYL."));
 const char* state="";
 switch(btView.state){
  case mp_bt::State::Idle:state=btTr("OFF","WYL.");break;
  case mp_bt::State::Scanning:state=btTr("SCAN / STOPPING","SKAN / ZATRZYMYWANIE");break;
  case mp_bt::State::Done:state=btTr("DONE / OFF","GOTOWE / WYL.");break;
  case mp_bt::State::Cancelled:state=btTr("CANCELLED / OFF","ANULOWANO / WYL.");break;
  case mp_bt::State::Error:state=btTr("ERROR","BLAD");break;
  case mp_bt::State::RestartRequired:state=btTr("RESTART REQUIRED","WYMAGANY RESTART");break;
 }
 textAt(String(btView.ble?"BLE | ":"CLASSIC | ")+state+" | "+String(btView.count)+(btView.full?"+":"")+
  (btView.error?" | ERR "+String(btView.error):String("")),24,183,2);
 if(btView.state!=mp_bt::State::Scanning){
  if(btOffset>=btView.count)btOffset=0;
  for(unsigned i=0;i<6&&btOffset+i<btView.count;i++){
   const auto& d=btView.devices[btOffset+i];
   char addr[18];snprintf(addr,sizeof(addr),"%02X:%02X:%02X:%02X:%02X:%02X",d.addr[0],d.addr[1],d.addr[2],d.addr[3],d.addr[4],d.addr[5]);
   int y=215+int(i)*30;
   textAt(d.name[0]?d.name:btTr("(unnamed)","(bez nazwy)"),24,y,2);
   textAt(addr,450,y,2);
   textAt(d.rssi==-127?String("RSSI N/A"):String(d.rssi)+" dBm",735,y,2);
   M5.Display.drawFastHLine(24,y+23,W-48,TFT_BLACK);
  }
  if(btOffset)button(btPager(0),btTr("PREV","WSTECZ"));
  if(btOffset+6<btView.count)button(btPager(1),btTr("NEXT","DALEJ"));
  if(btView.freeBefore)textAt("RAM "+String(btView.freeBefore/1024)+" / "+String(btView.freeAfter/1024)+" KiB",500,419,2);
 }else textAt(btTr("Results after scan. Wi-Fi policy unchanged.","Wyniki po skanie. Stan Wi-Fi bez zmian."),24,245,2);
 if(radioSettingsError)textAt(btTr("Settings save failed","Blad zapisu ustawien"),24,395,2);
}
static bool btTouch(int x,int y){
 if(saverNetwork){
  if(saverPanelButton().contains(x,y)){saverNetwork=false;return true;}
  if(pocketPanelTestButton().contains(x,y)){pocketStartRehearsal();return true;}
  if(saverModeButton(0).contains(x,y)||saverModeButton(1).contains(x,y)){saverMessage=saverStore(saverModeButton(0).contains(x,y)?"L":"B")?"OK":"ERROR";return true;}
  if(saverModeButton(2).contains(x,y)){showSaverPreview(false);return true;}
  return false;
 }
 if(!networkBt&&saverPanelButton().contains(x,y)){saverNetwork=true;saverMessage="";return true;}
 if(!networkBt&&ecoPowerButton().contains(x,y)){changePowerPolicy(mp_power::Policy(wifiAllowed,btAllowed,readerEco).economy(!readerEco));return true;}
 if(networkBtButton().contains(x,y)){
  if(networkBt)mp_bt::stop();
  networkBt=!networkBt;return true;
 }
 if(btPowerButton().contains(x,y)){changeRadioPolicy(wifiAllowed,!btAllowed);return true;}
 if(!networkBt){if(wifiPowerButton().contains(x,y)){changeRadioPolicy(wifiApplyError?wifiAllowed:!wifiAllowed,btAllowed);return true;}return false;}
 if(btAllowed&&(btButton(0).contains(x,y)||btButton(1).contains(x,y))){
  if(mp_bt::start(btButton(0).contains(x,y)))btOffset=0;
  return true;
 }
 if(btButton(2).contains(x,y)){mp_bt::stop();return true;}
 if(btView.state!=mp_bt::State::Scanning){
  if(btPager(0).contains(x,y)&&btOffset){btOffset-=6;return true;}
  if(btPager(1).contains(x,y)&&btOffset+6<btView.count){btOffset+=6;return true;}
 }
 return false;
}

static unsigned systemTab=0;
static bool diagAprsWorker=false,diagHistoryWorker=false;
static Rect systemTabButton(unsigned i){return {W-510+int(i)*245,140,230,38};}
static Rect systemServiceButton(){return {W-260,96,220,38};}
static const char* resetLabel(){
 switch(esp_reset_reason()){
  case ESP_RST_POWERON:return "POWER ON";
  case ESP_RST_EXT:return "EXTERNAL";
  case ESP_RST_SW:return "SOFTWARE";
  case ESP_RST_PANIC:return "PANIC";
  case ESP_RST_INT_WDT:return "INT WDT";
  case ESP_RST_TASK_WDT:return "TASK WDT";
  case ESP_RST_WDT:return "WDT";
  case ESP_RST_DEEPSLEEP:return "DEEP SLEEP";
  case ESP_RST_BROWNOUT:return "BROWNOUT";
  case ESP_RST_SDIO:return "SDIO";
  default:return "UNKNOWN";
 }
}
struct SystemSnapshot{
 uint32_t heap,heapMin,heapLargest,psram,psramTotal,psramLargest;
 mp_diag::State wifi,bt,sd,aprs,history;
 int btError,historyCode;
 unsigned btState;
 bool sensor;
};
static SystemSnapshot systemSnapshot(){
 SystemSnapshot v{};
 v.heap=ESP.getFreeHeap();v.heapMin=ESP.getMinFreeHeap();
 v.heapLargest=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 v.psram=ESP.getFreePsram();v.psramTotal=ESP.getPsramSize();
 v.psramLargest=heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 v.wifi=mp_diag::radio(wifiAllowed,WiFi.getMode()!=WIFI_OFF,wifiApplyError);
 mp_bt::Snapshot b;mp_bt::copy(b);
 v.btError=b.error;v.btState=unsigned(b.state);
 v.bt=mp_diag::radio(btAllowed,esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE||esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_UNINITIALIZED,b.state==mp_bt::State::RestartRequired||b.state==mp_bt::State::Error,true);
 v.sd=mp_diag::storage(storageMounted,storageVerified);
 v.aprs=mp_diag::service(wifiAllowed,diagAprsWorker,aprsOnline.load());
 v.historyCode=aprsHistoryStatus.load();
 v.history=mp_diag::service(wifiAllowed,diagHistoryWorker,v.historyCode>0);
 v.sensor=sensorLocal.valid;
 return v;
}
static void systemDiagnostics(){
 auto v=systemSnapshot();
 Serial.println("MP_SYSTEM_BEGIN");
 Serial.printf("MP_VERSION=0.6.6-webcontrol1\nMP_RESET_REASON=%d\nMP_RESET_LABEL=%s\nMP_UPTIME_MS=%llu\nMP_HEAP_FREE_BYTES=%lu\nMP_HEAP_MIN_BYTES=%lu\nMP_INTERNAL_LARGEST_BYTES=%lu\nMP_PSRAM_FREE_BYTES=%lu\nMP_PSRAM_TOTAL_BYTES=%lu\nMP_PSRAM_LARGEST_BYTES=%lu\n",int(esp_reset_reason()),resetLabel(),(unsigned long long)(esp_timer_get_time()/1000),(unsigned long)v.heap,(unsigned long)v.heapMin,(unsigned long)v.heapLargest,(unsigned long)v.psram,(unsigned long)v.psramTotal,(unsigned long)v.psramLargest);
 Serial.printf("MP_WIFI_STATE=%s\nMP_WIFI_MODE=%d\nMP_WIFI_POLICY=%u\nMP_WIFI_CONNECTED=%u\nMP_BT_STATE=%s\nMP_BT_POLICY=%u\nMP_BT_SCAN_STATE=%u\nMP_BT_ERROR=%d\nMP_BT_CONTROLLER=%d\nMP_BT_STACK=%d\n",mp_diag::name(v.wifi),int(WiFi.getMode()),unsigned(wifiAllowed),unsigned(connected),mp_diag::name(v.bt),unsigned(btAllowed),v.btState,v.btError,int(esp_bt_controller_get_status()),int(esp_bluedroid_get_status()));
 Serial.printf("MP_SD_STATE=%s\nMP_SD_MOUNTED=%u\nMP_SD_VERIFIED=%u\nMP_SD_TOTAL_BYTES=%llu\nMP_SD_FREE_CACHED_BYTES=%llu\nMP_APRS_STATE=%s\nMP_APRS_WORKER_CREATED=%u\nMP_HISTORY_STATE=%s\nMP_HISTORY_WORKER_CREATED=%u\nMP_HISTORY_CODE=%d\nMP_HTTP_STARTED=%u\nMP_SENSOR_LAST_VALID=%u\nMP_RADIO_SAVE_ERROR=%u\nMP_CPU_FAULT=%u\nMP_POCKET_POWER_OFF=0\nMP_SYSTEM_END=OK\n",mp_diag::name(v.sd),unsigned(storageMounted),unsigned(storageVerified),(unsigned long long)storageTotalBytes,(unsigned long long)storageFree(),mp_diag::name(v.aprs),unsigned(diagAprsWorker),mp_diag::name(v.history),unsigned(diagHistoryWorker),v.historyCode,unsigned(serverStarted),unsigned(v.sensor),unsigned(radioSettingsError),unsigned(ecoCpuFault));
}
static void systemDetailScreen(){
 auto v=systemSnapshot();
 auto pl=[](const char* en,const char* local){return uiLang==UiLang::PL?local:en;};
 button(systemTabButton(0),pl("OVERVIEW","OGOLNE"));button(systemTabButton(1),pl("MEMORY","PAMIEC"));button(systemServiceButton(),pl("SERVICES","USLUGI"));
 if(systemTab==0){
  infoRow(195,tr("Firmware"),"0.6.6-webcontrol1");
  infoRow(250,pl("Reset","Restart"),resetLabel());
  infoRow(305,tr("Uptime"),powerDuration(uint64_t(esp_timer_get_time()/1000)));
  textAt(String("SD: ")+mp_diag::name(v.sd)+" | "+storageMiB(storageFree())+" MiB",44,367,2);
  button(setupRect(),tr("SETUP"));
  button(sdLifecycleRect(),storageMounted?pl("UNMOUNT SD","ODMONTUJ SD"):pl("MOUNT SD","ZAMONTUJ SD"));
  if(connected)textAt("http://"+WiFi.localIP().toString()+"/",280,429,2);
 }else if(systemTab==1){
  const char* names[]={pl("Heap free","Wolny heap"),pl("Heap minimum","Minimum heap"),pl("Internal largest","Najwiekszy blok RAM"),pl("PSRAM free / total","PSRAM wolna / razem"),pl("PSRAM largest","Najwiekszy blok PSRAM")};
  String values[]={String(v.heap/1024),String(v.heapMin/1024),String(v.heapLargest/1024),String(v.psram/1024)+" / "+String(v.psramTotal/1024),String(v.psramLargest/1024)};
  for(unsigned i=0;i<5;i++){textAt(names[i],44,195+int(i)*46,2);textAt(values[i]+" KiB",540,195+int(i)*46,2);}
  textAt("USB: MP SYSTEM INFO",44,435,2);
 }else{
  const char* names[]={"Wi-Fi","Bluetooth","microSD","APRS-IS","APRS API","HTTP","SHT30"};
  String values[]={mp_diag::name(v.wifi),String(mp_diag::name(v.bt))+" / "+String(v.btError),mp_diag::name(v.sd),mp_diag::name(v.aprs),String(mp_diag::name(v.history))+" / "+String(v.historyCode),serverStarted?"STARTED":"OFF",v.sensor?"LAST OK":"N/A"};
  for(unsigned i=0;i<7;i++){int x=44+int(i%2)*(W/2-20),y=195+int(i/2)*50;textAt(names[i],x,y,2);textAt(values[i],x+180,y,2);}
  textAt(String("RF SAVE: ")+(radioSettingsError?"ERROR":"OK")+" | CPU: "+(ecoCpuFault?"ERROR":"OK"),44,410,2);
  textAt("USB: MP SYSTEM INFO",44,440,2);
 }
}
void drawDetail(unsigned i){
  if(i==2&&saverNetwork){saverPanelScreen();return;}
  if(i==2&&networkBt){btScreen();return;}
  if(i==1){meteoPausedScreen();return;}
  if(i==4){sensorScreen();return;}
  if(i==3){radarScreen();return;}
  auto& d=M5.Display;
  glyph(i,28,90);
  textAt(tiles[i].title,92,97,4);
  textAt(tiles[i].subtitle,92,136,2);
  d.drawRoundRect(24,175,W-48,H-245,10,TFT_BLACK);
  if(i==0){
    systemDetailScreen();
  }else if(i==2){
    button(networkBtButton(),"BLUETOOTH");
    button(wifiPowerButton(),wifiPolicyLabel());button(btPowerButton(),btPolicyLabel());
    button(ecoPowerButton(),readerEco?btTr("ECO: OFF","ECO: WYLACZ"):btTr("ECO: ON","ECO: WLACZ"));
    button(saverPanelButton(),btTr("SCREENSAVER","WYGASZACZ"));
    infoRow(195,"Wi-Fi",wifiApplyError?btTr("ERROR / RETRY","BLAD / PONOW"):!wifiAllowed?btTr("RF OFF","RADIO WYL."):connected?tr("Connected"):tr("Offline"));
    infoRow(250,"IPv4",connected?WiFi.localIP().toString():"N/A");
    infoRow(305,"RSSI",connected?String(WiFi.RSSI())+" dBm":"N/A");
    infoRow(360,"SSID",connected?WiFi.SSID():tr("Not connected"));
    textAt(String("BT: ")+(btAllowed?btTr("ON DEMAND","NA ZADANIE"):btTr("DISABLED","ZABLOKOWANY"))+" | "+btActualLabel(),44,410,2);
    if(radioSettingsError)textAt(btTr("Settings save failed","Blad zapisu ustawien"),44,439,2);
  }else if(i==7){
    powerScreen();
  }else{
    textAt(tr("MODULE IN DEVELOPMENT"),44,205,3);
    textAt(tr("No live data available yet."),44,265,2);
    textAt(tr("Use HOME to return to dashboard."),44,305,2);
  }
}

static Rect focusRects[56];static int focusCount=0;
static void collectFocus(){
 focusCount=0;auto add=[](Rect r){if(focusCount<56)focusRects[focusCount++]=r;};
 if(setupActive){add(homeRect());return;}
 if(!page){for(unsigned i=0;i<8;i++)add(tileRect(i));add(filesHomeButton());add(galleryHomeButton());add(readerHomeButton());}
 else if(page==readerPage){
  if(readerFull){focus=-1;return;}
  if(readerNavMode==1){for(int i=0;i<16;i++)if(readerNavEnabled(i))add(readerNavButton(i));}
  else if(readerNavMode==2){for(int i=0;i<readerTocRows()&&readerNavigation&&readerTocStart+i<readerNavigation->toc;i++)add(readerTocRow(i));if(readerTocStart)add(readerNavBottom(0));add(readerNavBottom(1));if(readerNavigation&&readerTocStart+readerTocRows()<readerNavigation->toc)add(readerNavBottom(2));}
  else if(readerNavMode==5||readerNavMode==8){
   bool marks=readerNavMode==5;unsigned count=marks?readerMarks.count:readerHits.count;
   for(int i=0;i<readerToolRows()&&readerListStart+i<count;i++){add(marks?readerMarkOpen(i):readerToolRow(i));if(marks&&readerMarksWritable)add(readerMarkDelete(i));}
   if(readerListStart)add(readerToolBottom(0));add(readerToolBottom(1));if(!marks){add(readerToolBottom(2));add(readerToolBottom(3));}if(readerListStart+readerToolRows()<count)add(readerToolBottom(4));
  }
  else if(readerNavMode==6){add(readerToolBottom(0));add(readerToolBottom(4));}
  else if(readerNavMode==7){for(unsigned i=0;i<readerKeyCount;i++)add(readerSearchKey(i));for(int i=0;i<5;i++)add(readerToolBottom(i));}
  else if(readerNavMode){for(int i=0;i<12;i++)add(readerNumKey(i));add(readerNavBottom(1));}
  else if(readerSettings){for(int row=0;row<9;row++){add(readerSettingButton(row,0));if(row==0||row==1||row==2||row==3||row==6)add(readerSettingButton(row,1));if(row==6)add(readerSettingButton(row,2));}add(readerSettingsDone());if(readerReady){add(readerSaverPreviewButton());add(readerPocketTestButton());}}
  else for(int i=0;i<6;i++)if(i==0||readerReady)add(readerControl(i));
  add(readerExitButton());add(readerOrientationButton());if(!readerSettings&&!readerNavMode)add(readerReloadButton());if(focus>=focusCount)focus=-1;return;
 }
 else if(page==galleryPage){if(galleryFull){focus=-1;return;}for(unsigned i=0;i<8;i++)if(i<3||galleryReady)add(galleryControl(i));if(galleryReady)add(gallerySaverButton());if(galleryReady&&galleryZoom)for(unsigned i=0;i<4;i++)add(galleryPanButton(i));}
 else if(page==filesPage){
  if(faMode==2){for(int i=0;i<4;i++)add(faMenuButton(i));}
  else if(faMode==3){for(int i=0;i<40;i++)add(faKey(i));for(int i=0;i<5;i++)add(faBottom(i));}
  else if(faMode==4){add(faMenuButton(0));add(faMenuButton(3));}
  else if(faMode==5)add(faMenuButton(0));
  else if(filesDetail){add(filesDetailBack());if(faAllowed(sdJoin(filesPath,filesSelected.name)))add({240,420,210,36});if(galleryFormat(filesSelected.name)||readerSupported(filesSelected.name))add(galleryOpenButton());}
  else if(storageMounted){if(filesPath!="/")add(filesUp());add(filesSortButton());if(faCanCreate()){add(faNew());add(faManage());}if(filesPrev)add(filesBackPage());if(filesMore)add(filesNextPage());for(unsigned i=0;i<filesCount;i++)add(filesRow(i));}
 }
 else if(page==3&&saverNetwork){add(saverPanelButton());add(pocketPanelTestButton());for(unsigned i=0;i<3;i++)add(saverModeButton(i));}
 else if(page==3){add(networkBtButton());add(btPowerButton());if(networkBt){if(btAllowed){add(btButton(0));add(btButton(1));}add(btButton(2));if(btView.state!=mp_bt::State::Scanning){if(btOffset)add(btPager(0));if(btOffset+6<btView.count)add(btPager(1));}}else{add(wifiPowerButton());add(ecoPowerButton());add(saverPanelButton());}}
 else if(page==8){for(unsigned i=0;i<4;i++)add(powerTab(i));if(powerSelectedTab==2)for(unsigned i=0;i<4;i++)add(powerWindowButton(i));if(powerSelectedTab==3)for(unsigned i=0;i<3;i++)add(powerProfileButton(i));}
 else if(page==1){add(systemTabButton(0));add(systemTabButton(1));add(systemServiceButton());if(systemTab==0){add(setupRect());add(sdLifecycleRect());}}
 else if(page==5){add(sensorTab(0));add(sensorTab(1));}
 else if(page==4){
   for(int i=0;i<3;i++)add(radarTab(i));
   if(radarMode==0){for(int j=0;j<min(shownCount,6);j++)add({435,199+j*43,495,40});}
   if(radarMode==1){for(int i=0;i<3;i++)if(fresh(displayed[i]))add({26,161+i*100,908,88});}
   if(radarMode==2){add(radarNext());for(int j=0;j<6&&listStart+j<shownCount;j++)add({24,161+j*52,910,48});}
 }
 if(page)add(homeRect());if((page==filesPage&&faMode>=2)||(page==readerPage&&readerSettings))return;add(rotateRect());add(refreshRect());
 if(focus>=focusCount)focus=-1;
}
static void drawSetup(){
 textAt(tr("SHARED SETUP"),35,105,4);
 if(setupAP){
 textAt(tr("Connect phone / PC to this temporary Wi-Fi:"),35,165,2);
 infoRow(210,tr("Wi-Fi network"),apName);
 infoRow(265,tr("Password"),apPassword);
 infoRow(320,tr("Open browser"),"http://192.168.4.1/");
 textAt(tr("Closes after 5 minutes. HOME cancels."),35,400,2);
 }else{
 textAt(tr("Use your existing Wi-Fi connection"),35,165,2);
 infoRow(210,tr("Open browser"),"http://"+WiFi.localIP().toString()+"/");
 infoRow(265,tr("Login"),"admin");
 infoRow(320,tr("Password"),apPassword);
 textAt(tr("HOME closes this screen only"),35,400,2);
 }
}
void draw(){
  if(saverPreview||pocketRehearsal)return;
  if(page!=3||setupActive)saverNetwork=false;
  ecoCpuBusy();
  if((page!=3||setupActive)&&networkBt){mp_bt::stop();networkBt=false;}
  auto& d=M5.Display;
  uint8_t wanted=(!setupActive&&page==readerPage)?readerDisplayRotation():rotation;
  if(d.getRotation()!=wanted)d.setRotation(wanted);
  W=d.width(); H=d.height();
  if(!setupActive&&page==filesPage){if(faMode<2)filesPrepare();else if(!storageMounted){filesReset();filesPrepare();}}
  if(!setupActive&&page==galleryPage){galleryPrepare();if(!galleryReady)galleryFull=false;galleryViewport();}else if(galleryReady||galleryFrameReady)galleryRelease();
  if(!setupActive&&page==readerPage){readerPrepare();if(!readerReady){readerFull=false;readerSettings=false;}readerViewport();}else if(readerData||readerReady)readerRelease();
  uiLang=setupActive?globalLang():page==readerPage?moduleLang(mp_locale::Reader):page==galleryPage?moduleLang(mp_locale::Gallery):globalLang();
  d.startWrite();
  d.fillScreen(TFT_WHITE);
  if(!setupActive&&page==readerPage&&readerFull&&readerFrameReady){readerFrame.pushSprite(0,0);readerMarkIcon(true);if(readerFullProgress)readerProgressDraw(H-19);readerShownSeconds=-1;readerCountdown();focus=-1;collectFocus();d.endWrite();return;}
  if(!setupActive&&page==galleryPage&&galleryFull&&galleryFrameReady){galleryFrame.pushSprite(0,0);focus=-1;collectFocus();d.endWrite();return;}
  if(!setupActive&&page==readerPage)readerHeader();else drawHeader();
  if(setupActive)drawSetup();else if(page==0)drawHome();else if(page==filesPage)filesScreen();else if(page==galleryPage)galleryScreen();else if(page==readerPage)readerScreen();else{uiLang=moduleLang(page-1);drawDetail(page-1);}
  if(setupActive||(page!=readerPage&&page!=galleryPage))uiLang=globalLang();
  if(!setupActive&&page==readerPage)readerFooter();else{
  d.drawFastHLine(20,H-50,W-40,TFT_BLACK);
  if(setupActive)button(homeRect(),tr("CANCEL"));
  else if(page)button(homeRect(),tr("HOME"));
  else {button(filesHomeButton(),tr("FILES"));button(galleryHomeButton(),tr("GALLERY"));button(readerHomeButton(),tr("READER"));}
  if(!setupActive&&!(page==filesPage&&faMode>=2)&&!(page==readerPage&&readerSettings)){button(rotateRect(),tr("ROTATE"));button(refreshRect(),tr("REFRESH"));}
  if(page||setupActive)textAt(rotationSaved ? (rotation==3?"v0.6.6-webcontrol1 | 180 deg":"v0.6.6-webcontrol1 | 0 deg") : tr("Rotation not saved"),W/2-125,H-34,2);
  else textAt("v0.6.6-webcontrol1",510,H-34,1);
  }
  collectFocus();
  if(focus>=0&&focus<focusCount){Rect r=focusRects[focus];d.drawRoundRect(r.x+3,r.y+3,r.w-6,r.h-6,5,TFT_BLACK);d.drawRoundRect(r.x+4,r.y+4,r.w-8,r.h-8,4,TFT_BLACK);d.drawRoundRect(r.x-2,r.y-2,r.w+4,r.h+4,6,TFT_BLACK);}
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

static bool prepareSetupPassword(){
 if(!prefs.begin("multipanel",false))return false;
 String saved=prefs.getString("setup_pin","");
 bool valid=saved.length()==8;
 for(unsigned i=0;i<saved.length();i++)if(saved[i]<'0'||saved[i]>'9')valid=false;
 if(!valid){
   saved=String(10000000UL+(esp_random()%90000000UL));
   valid=prefs.putString("setup_pin",saved)==saved.length()&&prefs.getString("setup_pin","")==saved;
 }
 prefs.end();
 if(valid)apPassword=saved;
 return valid;
}
static void startSetup(){
 if(setupActive)return;
 if(!wifiAllowed||wifiApplyError){page=3;networkBt=false;focus=-1;draw();Serial.println("SETUP_WIFI_DISABLED");return;}
 if(!prepareSetupPassword()){Serial.println("SETUP_PIN_NVS_ERROR");return;}
 if(WiFi.status()==WL_CONNECTED){
   setupAP=false;setupActive=true;setupStarted=millis();focus=-1;draw();return;
 }
 aprsPause=true;
 if(serverStarted){server.stop();serverStarted=false;}
 WiFi.disconnect(false,false);WiFi.mode(WIFI_AP);
 newSetupNonce();
 apName="MultiPanel-Setup-"+String((uint32_t)ESP.getEfuseMac()&0xffff,HEX);
 if(!WiFi.softAP(apName.c_str(),apPassword.c_str(),1,0,1)){WiFi.mode(WIFI_STA);if(ssid.length())WiFi.begin(ssid.c_str(),password.c_str());aprsPause=false;Serial.println("SETUP_AP_FAILED");return;}
 connected=false;setupAP=true;setupActive=true;setupStarted=millis();focus=-1;server.begin();serverStarted=true;draw();
}
static void stopSetup(){
 if(!setupActive)return;
 if(setupAP){
 server.stop();serverStarted=false;WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);if(ssid.length())WiFi.begin(ssid.c_str(),password.c_str());
 aprsPause=false;aprsRefresh=true;newSetupNonce();
 }
 setupAP=false;setupActive=false;page=0;focus=-1;draw();
}
static void activateAt(int x,int y){
 if(!setupActive&&page==readerPage&&!readerFull&&readerSettings&&readerReady&&readerPocketTestButton().contains(x,y)){if(!pocketStartRehearsal()){Serial.println("MP_POCKET_REHEARSE=REFUSED");draw();}return;}
 if(!setupActive&&page==readerPage&&!readerFull&&readerSettings&&readerReady&&readerSaverPreviewButton().contains(x,y)){showSaverPreview(true);if(!saverPreview)draw();return;}
 if(setupActive){if(homeRect().contains(x,y)&&!rebootAt)stopSetup();return;}
 if(page==readerPage){
  if(readerFull){if(readerTouch(x,y)){focus=-1;draw();}return;}
  if(readerExitButton().contains(x,y)){page=0;readerRelease();focus=-1;draw();}
  else if(readerOrientationButton().contains(x,y)){readerToggleOrientation();focus=-1;draw();}
  else if(!readerSettings&&!readerNavMode&&readerReloadButton().contains(x,y)){String p=readerPath;readerOpen(p);focus=-1;draw();}
  else if(readerTouch(x,y)){focus=-1;draw();}
  return;
 }
 if(page==galleryPage&&galleryFull){galleryTouch(x,y);focus=-1;draw();return;}
 if(page==filesPage&&faMode>=2){if(homeRect().contains(x,y)){filesReset();page=0;focus=-1;draw();}else if(faTouch(x,y)){focus=-1;draw();}return;}
 if(rotateRect().contains(x,y)){focus=-1;rotatePanel();}
 else if(refreshRect().contains(x,y)){if(page==5){sensorRequested=true;}if(page==filesPage)filesReset();if(page==galleryPage){galleryDirty=true;galleryEpoch=sdAdminEpoch;}if(page==readerPage){String p=readerPath;readerOpen(p);}draw();}
 else if(page&&homeRect().contains(x,y)){page=0;focus=-1;draw();}
 else if(page==3&&btTouch(x,y)){focus=-1;draw();}
 else if(page==8&&(powerTab(0).contains(x,y)||powerTab(1).contains(x,y)||powerTab(2).contains(x,y)||powerTab(3).contains(x,y))){for(unsigned i=0;i<4;i++)if(powerTab(i).contains(x,y)){powerSelectedTab=i;break;}focus=-1;draw();}
 else if(page==8&&powerSelectedTab==3){for(unsigned i=0;i<3;i++)if(powerProfileButton(i).contains(x,y)){auto current=mp_power::Policy(wifiAllowed,btAllowed,readerEco);auto next=mp_power::selectProfile(mp_power::Profile(i),current);if(next.encode()!=current.encode()||radioSettingsError||wifiApplyError)changePowerPolicy(next);focus=-1;draw();break;}}
 else if(page==8&&powerSelectedTab==2){for(unsigned i=0;i<4;i++)if(powerWindowButton(i).contains(x,y)){powerHistoryWindow=i;focus=-1;draw();break;}}
 else if(page==5&&(sensorTab(0).contains(x,y)||sensorTab(1).contains(x,y))){sensorGraph=sensorTab(1).contains(x,y);focus=-1;draw();}
 else if(page==1&&(systemTabButton(0).contains(x,y)||systemTabButton(1).contains(x,y)||systemServiceButton().contains(x,y))){systemTab=systemServiceButton().contains(x,y)?2:systemTabButton(1).contains(x,y)?1:0;focus=-1;draw();}
 else if(page==1&&systemTab==0&&setupRect().contains(x,y))startSetup();
 else if(page==1&&systemTab==0&&sdLifecycleRect().contains(x,y)){const char* error=sdLifecycle(!storageMounted);if(error)Serial.println(String("SD_LIFECYCLE_ERROR=")+error);focus=-1;localeRedraw=true;}
 else if(page==4&&radarTouch(x,y)){focus=-1;draw();}
 else if(page==galleryPage&&galleryTouch(x,y)){focus=-1;draw();}
 else if(page==readerPage&&readerTouch(x,y)){focus=-1;draw();}
 else if(!page&&readerHomeButton().contains(x,y)){page=filesPage;filesEnter();filesPath="/multipanel/books";focus=-1;draw();}
 else if(!page&&galleryHomeButton().contains(x,y)){page=filesPage;filesEnter();filesPath="/multipanel/images";focus=-1;draw();}
 else if(page==filesPage&&filesTouch(x,y)){focus=-1;draw();}
 else if(!page&&filesHomeButton().contains(x,y)){page=filesPage;filesEnter();focus=-1;draw();}
 else if(!page){for(unsigned i=0;i<8;i++)if(tileRect(i).contains(x,y)){page=i+1;if(page==5){sensorRequested=true;}focus=-1;draw();break;}}
}
// Isolated recovery path: no application preferences, SD, network services,
// worker tasks or normal serial file-management commands are initialized.
static bool recoveryActive=false;
static bool recoveryRfOff=false;
static mp_recovery::ExitGesture recoveryExit;
static bool recoveryRequested(){
 M5.update();mp_recovery::BootGesture gesture(millis(),M5.BtnA.isPressed());
 while(gesture.pending()){
  if(gesture.sample(millis(),M5.BtnA.isPressed()))return true;
  delay(20);M5.update();
 }
 return false;
}
static void recoveryInfo(){
 Serial.printf("MP_RECOVERY=1\nMP_RECOVERY_RF_OFF=%u\nMP_RECOVERY_SD_MOUNTED=%u\nMP_RECOVERY_RESET_REASON=%d\nMP_RECOVERY_HEAP=%lu\nMP_RECOVERY_PSRAM=%lu\nMP_RECOVERY_END=OK\n",
 unsigned(recoveryRfOff),unsigned(storageMounted),int(esp_reset_reason()),(unsigned long)ESP.getFreeHeap(),(unsigned long)ESP.getFreePsram());
}
static void recoveryBegin(){
 recoveryActive=true;
 wifiAllowed=false;btAllowed=false;readerEco=false;
 WiFi.persistent(false);WiFi.setAutoReconnect(false);
 recoveryRfOff=WiFi.mode(WIFI_OFF)&&WiFi.getMode()==WIFI_OFF&&
  esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_IDLE&&
  esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_UNINITIALIZED;
 auto& d=M5.Display;d.setRotation(3);d.setEpdMode(epd_mode_t::epd_quality);
 d.startWrite();d.fillScreen(TFT_WHITE);d.setTextColor(TFT_BLACK,TFT_WHITE);
 d.setTextSize(4);d.setCursor(28,30);d.print("MULTIPANEL / RECOVERY");
 d.setTextSize(2);d.setCursor(28,105);d.print(recoveryRfOff?"RF OFF / SD NOT MOUNTED":"RF STATE ERROR / SD NOT MOUNTED");
 d.setCursor(28,155);d.print("Application settings not loaded. No data erased.");
 d.setCursor(28,205);d.print("Ustawienia aplikacji pominiete. Dane zachowane.");
 d.setCursor(28,265);d.print("Release keys. Hold side key C 2 s, then release.");
 d.setCursor(28,305);d.print("Zwolnij klawisze. Przytrzymaj C 2 s i zwolnij.");
 d.setCursor(28,370);d.print("USB 115200: MP RECOVERY INFO");
 d.setCursor(28,410);d.print("USB: MP RECOVERY RESTART");
 d.endWrite();recoveryInfo();
}
static void recoveryPoll(){
 M5.update();
 // Side A must be released as well before accepting exit.
 bool pressed=M5.BtnC.isPressed();
 if(M5.BtnA.isPressed()){recoveryExit=mp_recovery::ExitGesture{};}
 else if(recoveryExit.sample(millis(),pressed)){Serial.println("MP_RECOVERY_RESTART");Serial.flush();ESP.restart();return;}
 static char line[80];static unsigned len=0;static bool overflow=false;
 for(unsigned i=0;i<256&&Serial.available();i++){
  int c=Serial.read();if(c<0)break;if(c=='\r')continue;
  if(c=='\n'){
   if(!overflow){line[len]=0;
    if(!strcmp(line,"MP RECOVERY INFO"))recoveryInfo();
    else if(!strcmp(line,"MP RECOVERY RESTART")){Serial.println("MP_RECOVERY_RESTART");Serial.flush();ESP.restart();return;}
    else Serial.println("MP_RECOVERY_COMMAND=REFUSED");}
   len=0;overflow=false;continue;
  }
  if(c<32||c>126||len>=sizeof(line)-1){overflow=true;continue;}
  if(!overflow)line[len++]=char(c);
 }
 delay(30);
}
void setup(){
  Serial.setRxBufferSize(4096);
  Serial.begin(115200);
  Serial.printf("MP_BOOT_RESET_REASON=%d\n",int(esp_reset_reason()));
  auto cfg=M5.config();
  M5.begin(cfg);
  if(recoveryRequested()){recoveryBegin();return;}
  normalCpuMHz=getCpuFrequencyMhz();ecoClock.busy(millis());
  storageInit();
  Serial.println("SD_STATUS="+storageStatus);
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  if(prefs.begin("multipanel",true)){
    ssid=prefs.getString("ssid",""); password=prefs.getString("password","");
    rotation=prefs.getUChar("rotation",3);
    const auto policy=mp_power::Policy::decode(prefs.getUChar("radio_v1",1));
    wifiAllowed=policy.wifi;btAllowed=policy.bt;readerEco=policy.eco;
    String lang=prefs.getString("lang_v2","");if(!localeValid(lang))lang=prefs.getString("lang_v1","eiiiiiiii");mp_locale::expand(lang.c_str(),lang.length(),localeConfig);
    prefs.end();
  }else{wifiAllowed=false;btAllowed=false;radioSettingsError=true;}
  if(prefs.begin("multipanel",true)){
    aprsCall=prefs.getString("ac","SP7UTO");
    aprsRadius=constrain(prefs.getUInt("ar",15),1U,100U);
    aprsAll=prefs.getBool("aa",false);
    aprsLat=prefs.getFloat("lat",51.590748f);aprsLon=prefs.getFloat("lon",18.736974f);
    const char* defaults[]={"SP7UTO-4","SP7UTO-7","SP7UTO-9"};
    for(int i=0;i<3;i++)aprsWatch[i]=prefs.getString(("aw"+String(i)).c_str(),defaults[i]);
    String record=prefs.getString("setup_v1","");prefs.end();if(record.length())loadSetupRecord(record);
  }else{aprsCall="SP7UTO";aprsWatch[0]="SP7UTO-4";aprsWatch[1]="SP7UTO-7";aprsWatch[2]="SP7UTO-9";}
  saverLoad();
  loadSensorCorrections();
  if(rotation!=1 && rotation!=3)rotation=3;
  M5.Display.setRotation(rotation);
  WiFi.persistent(false);
  wifiApplyError=!applyWifiPolicy();
  prepareSetupPassword();newSetupNonce();
  server.on("/",HTTP_GET,setupForm);
  server.on("/save",HTTP_POST,saveSetup);
  server.on("/aprs",HTTP_GET,aprsDiagnostics);
  server.on("/power",HTTP_GET,powerWebPage);
  server.on("/power.csv",HTTP_GET,powerWebCsv);
  server.on("/rf",HTTP_GET,webRfPage);
  server.on("/rf",HTTP_POST,webRfSave);
  server.on("/saver",HTTP_GET,webSaverPage);
  server.on("/saver",HTTP_POST,webSaverSave);
  server.on("/saver-image",HTTP_GET,webSaverImageGet);
  server.on("/storage",HTTP_GET,storageDiagnostics);
  server.on("/files",HTTP_GET,storageBrowse);
  server.on("/sd-download",HTTP_GET,storageDownload);
  server.on("/sd-upload",HTTP_POST,storageUploadFinish,storageUploadData);
  server.on("/sd-mkdir",HTTP_POST,storageMkdir);
  server.on("/sd-manage",HTTP_GET,storageManage);
  server.on("/sd-move",HTTP_POST,storageMove);
  server.on("/sd-delete",HTTP_POST,storageDelete);
  server.on("/sd-lifecycle",HTTP_POST,storageLifecyclePost);
  server.on("/sd-temp",HTTP_GET,storageTempConfirm);
  server.on("/sd-temp-delete",HTTP_POST,storageTempDelete);
  server.on("/language",HTTP_POST,saveLocale);
  server.on("/sensor-calibration",HTTP_POST,saveSensorCorrections);
  aprsConfigLock=xSemaphoreCreateMutex();
  if(aprsConfigLock){diagAprsWorker=xTaskCreate(aprsWorker,"aprs",12288,nullptr,1,nullptr)==pdPASS;diagHistoryWorker=xTaskCreate(aprsHistoryWorker,"aprs-history",12288,nullptr,1,nullptr)==pdPASS;if(!diagHistoryWorker)aprsHistoryStatus=-7;}
  powerStatsPoll(true);
  draw();
  Serial.printf("MULTIPANEL_UI_READY width=%d height=%d\n",W,H);
}
void loop(){
  if(recoveryActive){recoveryPoll();return;}
  if(webRfPending){
   if(millis()-webRfAt>=500U){webRfPending=false;applySavedPowerPolicy(webRfPolicy);if(page==3||page==8)draw();}
   delay(20);return;
  }
  if(ecoCpuLow&&!readerEcoActive())ecoCpuBusy();
  M5.update();
  powerStatsPoll();
  if(pocketRehearsal){pocketPollRehearsal();delay(30);return;}
  if(saverPreview){if(M5.Touch.getDetail().wasPressed()||M5.BtnB.wasReleased()||M5.BtnA.wasPressed()||M5.BtnC.wasPressed()||millis()-saverPreviewAt>=15000UL||Serial.available()){saverPreview=false;readerAuto.reset();focus=-1;draw();}delay(30);return;}
  if(Serial.available()||usbPutActive)ecoCpuBusy();
  sdSerialPoll();
  if(pocketRehearsal)return;
  if(usbPutActive){delay(1);return;}
  powerHistoryPoll();
  if(!rebootAt&&!setupActive&&!readerEcoActive())cacheService();
  if(rebootAt&&int32_t(millis()-rebootAt)>=0)ESP.restart();
  if(setupAP&&setupActive){sdHandleClient();if(!rebootAt&&millis()-setupStarted>=300000UL)stopSetup();}
  else if(wifiAllowed&&!wifiApplyError) {
    bool now=WiFi.status()==WL_CONNECTED;
    if(now!=connected){connected=now;draw();}
    if(connected){if(!serverStarted){server.begin();serverStarted=true;}sdHandleClient();}
    else if(setupActive&&!setupAP){setupActive=false;page=1;focus=-1;draw();}
  }
  if(webRfPending)return;
  if(localeRedraw){localeRedraw=false;focus=-1;draw();}
  if(!setupActive&&page==3&&btUiRevision!=mp_bt::revision()){btUiRevision=mp_bt::revision();focus=-1;draw();}
  static uint32_t bStart=0;static bool bDown=false,bLong=false;
  bool ignoreB=pocketIgnoreB;if(ignoreB){bDown=false;bLong=false;if(!M5.BtnB.isPressed())pocketIgnoreB=false;}
  if(M5.BtnA.wasPressed()||M5.BtnC.wasPressed()||M5.BtnB.wasPressed()||M5.BtnB.wasReleased()||M5.BtnB.isPressed()||M5.Touch.getDetail().wasPressed())ecoCpuBusy();
  if(!ignoreB&&M5.BtnB.wasPressed()){bStart=millis();bDown=true;bLong=false;}
  if(!ignoreB&&bDown&&M5.BtnB.isPressed()&&!bLong&&millis()-bStart>=800){bLong=true;if(setupActive){if(!rebootAt)stopSetup();}else{page=0;focus=-1;draw();}}
  if(!ignoreB&&M5.BtnB.wasReleased()&&bDown){bDown=false;if(!bLong){if(page==readerPage&&readerFull){readerToggleFull();focus=-1;draw();}else if(page==galleryPage&&galleryFull){galleryToggleFull();focus=-1;draw();}else if(focus>=0&&focus<focusCount){Rect r=focusRects[focus];activateAt(r.x+r.w/2,r.y+r.h/2);}else{focus=0;draw();}}}
  if(pocketRehearsal)return;
  int delta=M5.BtnA.wasPressed()?-1:(M5.BtnC.wasPressed()?1:0);
  if(rotation==3)delta=-delta;
  if(delta&&page==readerPage&&readerFull){if(delta>0?readerNext():readerPrev()){focus=-1;draw();}}
  else if(delta&&page==galleryPage&&galleryFull){if(galleryAdjacent(delta)){focus=-1;draw();}}
  else if(delta&&focusCount){focus=focus<0?(delta>0?0:focusCount-1):(focus+delta+focusCount)%focusCount;draw();}
  auto t=M5.Touch.getDetail();if(t.wasPressed()){focus=-1;activateAt(t.x,t.y);}
  if(pocketRehearsal)return;
  if(!setupActive&&page==filesPage&&faMode>=2&&(!storageMounted||faEpoch!=sdAdminEpoch)&&faMode!=5){filesReset();focus=-1;draw();}
  if(!setupActive&&page==galleryPage&&galleryReady&&(!storageMounted||galleryEpoch!=sdAdminEpoch)){focus=-1;draw();}
  if(!setupActive&&!rebootAt&&!sdUploadSeen&&!usbPutActive&&!readerEcoActive()){if(sensorLocalPoll()&&page==5)draw();}
  if(!setupActive&&page==4){uint32_t elapsed=millis()-radarDrawAt;if(elapsed>=60000UL||(elapsed>=15000UL&&(radarRevision!=aprsRevision.load()||radarOnline!=aprsOnline.load()))){focus=-1;draw();}}
  if(!setupActive&&page==readerPage&&readerReady&&(!storageMounted||readerEpoch!=sdAdminEpoch)){focus=-1;draw();}
  if(page==readerPage&&readerReady&&!rebootAt&&!sdUploadSeen&&!usbPutActive){
   uint32_t now=millis();
   if(readerPositionDirty&&((!readerPrefs.automatic&&now-readerChangedAt>=5000UL)||now-readerLastSave>=60000UL)){ecoCpuBusy();readerSavePosition();}
   if((readerPrefsDirty||readerPortraitDirty||readerProgressDirty)&&!readerSettings){ecoCpuBusy();readerSavePrefs();}
   bool eligible=readerAutoEligible();
   if(!eligible&&readerAuto.armed)readerAutoLog("PAUSE");
   if(readerAuto.sync(now,eligible))readerAutoLog("ARM");
   if(eligible&&readerAuto.due(now,readerIntervalMs())){
    ecoCpuBusy();readerAutoLog("TURN");
    if(readerNext(true)){focus=-1;draw();}
    else{readerAuto.reset();readerAutoLog("NO_PROGRESS");}
   }else if(eligible&&readerPrefs.indicator&&readerShownSeconds!=(readerRemaining()+4)/5*5){ecoCpuBusy();M5.Display.startWrite();readerCountdown();M5.Display.endWrite();}
  }
  if(!rebootAt&&!sdUploadSeen&&!usbPutActive&&!(page==galleryPage&&galleryFull)&&!(page==readerPage&&readerFull)){if(page==readerPage)readerClockPoll();else panelClockPoll();}
  ecoCpuIdle(readerEcoActive()&&readerReady&&!readerSettings&&!readerNavMode&&!rebootAt&&!sdUploadSeen&&!usbPutActive&&!Serial.available());
  delay(30);
}
