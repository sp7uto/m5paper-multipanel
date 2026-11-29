#pragma once
#include <stddef.h>
#include "aprs.h"
#include "storage.h"

// All disk access on the main task. Snapshots use only a short RAM mutex
// section; never hold it while doing SD I/O. No credentials are persisted.
static constexpr char cacheDir[]="/multipanel/aprs";
static constexpr const char* cachePaths[2]={"/multipanel/aprs/cache-a.bin","/multipanel/aprs/cache-b.bin"};
static constexpr uint32_t cacheMagic=0x4D504143UL; // MPAC
static constexpr uint32_t cacheSchema=1;
struct CacheRow {
 char call[16];uint32_t utc;float lat,lon,speed,course,altitude;
 uint8_t history,symbol,table,watchSlot;
};
struct CacheImage {
 uint32_t magic,schema,sequence,scope,savedAt,count;
 CacheRow rows[64];
 uint32_t crc;
};
static_assert(sizeof(CacheRow)==44,"Unexpected cache row ABI");
static_assert(sizeof(CacheImage)==2844,"Unexpected cache image ABI");
static CacheImage cacheRead[2],cacheWrite;
static bool cacheLoaded=false,cacheSlotValid[2]={false,false};
static int cacheActive=-1;
static uint32_t cacheSequence=0,cacheScope=0,cacheLastAttempt=0,cacheLastWrite=0,cacheLastRevision=0;
static uint32_t cacheRestored=0,cacheRestoreEligible=0,cacheExpired=0,cacheSaved=0,cacheWrites=0;
static uint32_t cachePayloadCrc=0;
static bool cacheHavePayload=false,cacheAttempted=false;
static String cacheStatus="WAIT_CLOCK";
static uint32_t cacheCrcUpdate(uint32_t c,const void* data,size_t size){
 const uint8_t* p=static_cast<const uint8_t*>(data);
 while(size--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^((c&1)?0xEDB88320UL:0);}
 return c;
}
static uint32_t cacheCrc(const void* data,size_t size){return cacheCrcUpdate(0xFFFFFFFFUL,data,size)^0xFFFFFFFFUL;}
static uint32_t cacheConfigScopeLocked(){
 uint32_t c=0xFFFFFFFFUL;
 c=cacheCrcUpdate(c,aprsCall.c_str(),aprsCall.length()+1);
 c=cacheCrcUpdate(c,&aprsLat,sizeof(aprsLat));c=cacheCrcUpdate(c,&aprsLon,sizeof(aprsLon));
 c=cacheCrcUpdate(c,&aprsRadius,sizeof(aprsRadius));uint8_t all=aprsAll?1:0;c=cacheCrcUpdate(c,&all,1);
 for(int i=0;i<3;i++)c=cacheCrcUpdate(c,aprsWatch[i].c_str(),aprsWatch[i].length()+1);
 return c^0xFFFFFFFFUL;
}
static uint32_t cacheConfigScope(){
 if(!aprsConfigLock)return 0;
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);uint32_t c=cacheConfigScopeLocked();xSemaphoreGive(aprsConfigLock);return c;
}
static bool cacheReadSlot(int slot,CacheImage& image){
 memset(&image,0,sizeof(image));File f=SD.open(cachePaths[slot],FILE_READ);
 if(!f||f.isDirectory()||f.size()!=sizeof(image)){f.close();return false;}
 bool ok=f.read(reinterpret_cast<uint8_t*>(&image),sizeof(image))==sizeof(image);f.close();
 return ok&&image.magic==cacheMagic&&image.schema==cacheSchema&&image.count<=64&&image.savedAt>=1700000000UL&&image.savedAt<=2147483647UL&&image.crc==cacheCrc(&image,offsetof(CacheImage,crc));
}
static bool cacheRowValid(const CacheRow& r,const CacheImage& image){
 if(!memchr(r.call,0,sizeof(r.call))||!aprsValidCall(String(r.call)))return false;
 if(r.utc<1700000000UL||r.utc>image.savedAt||!isfinite(r.lat)||!isfinite(r.lon)||fabsf(r.lat)>90||fabsf(r.lon)>180)return false;
 if(r.history>1||r.watchSlot>3)return false;
 if((r.symbol&&(r.symbol<33||r.symbol>126))||(r.table&&(r.table<33||r.table>126)))return false;
 if(isinf(r.speed)||isinf(r.course)||isinf(r.altitude))return false;
 return true;
}
static uint32_t cacheDataCrc(const CacheImage& im){
 uint32_t c=cacheCrcUpdate(0xFFFFFFFFUL,&im.scope,sizeof(im.scope));
 c=cacheCrcUpdate(c,&im.count,sizeof(im.count));
 return cacheCrcUpdate(c,im.rows,im.count*sizeof(CacheRow))^0xFFFFFFFFUL;
}
static void cacheMediaChanged(){
 cacheLoaded=false;cacheSlotValid[0]=cacheSlotValid[1]=false;cacheActive=-1;cacheSequence=0;
 cacheSaved=0;cacheHavePayload=false;cacheRestored=0;cacheRestoreEligible=0;cacheExpired=0;cacheStatus=storageMounted?"WAIT_CLOCK":"UNMOUNTED";
}
static void cacheLoad(uint32_t now,uint32_t scope){
 cacheLoaded=true;cacheScope=scope;cacheRestored=0;cacheRestoreEligible=0;cacheExpired=0;cacheSaved=0;
 cacheSlotValid[0]=cacheReadSlot(0,cacheRead[0]);cacheSlotValid[1]=cacheReadSlot(1,cacheRead[1]);
 cacheActive=cacheSlotValid[0]?0:cacheSlotValid[1]?1:-1;
 if(cacheSlotValid[0]&&cacheSlotValid[1]&&int32_t(cacheRead[1].sequence-cacheRead[0].sequence)>0)cacheActive=1;
 cacheSequence=cacheActive<0?0:cacheRead[cacheActive].sequence;
 cacheHavePayload=false;
 // Sequence is global across configuration changes. Restore only matching scope,
 // prefer newer matching snapshot; never fall back on old data if the newest
 // valid snapshot for this scope is future-dated.
 int chosen=-1;
 for(int i=0;i<2;i++)if(cacheSlotValid[i]&&cacheRead[i].scope==scope&&(chosen<0||int32_t(cacheRead[i].sequence-cacheRead[chosen].sequence)>0))chosen=i;
 if(chosen<0){cacheStatus=cacheActive<0?"EMPTY_OR_INVALID":"SCOPE_CHANGED";return;}
 const CacheImage& im=cacheRead[chosen];
 if(im.savedAt>now){cacheStatus="FUTURE_SNAPSHOT";return;}
 cacheSaved=im.count;cachePayloadCrc=cacheDataCrc(im);cacheHavePayload=true;
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);
 if(aprsCall.length()&&cacheConfigScopeLocked()==scope){
  for(unsigned i=0;i<im.count;i++){
   const auto& row=im.rows[i];
   if(!cacheRowValid(row,im)||row.utc>now||now-row.utc>=1800){cacheExpired++;continue;}
   AprsStation p;strlcpy(p.call,row.call,sizeof(p.call));p.lat=row.lat;p.lon=row.lon;p.speed=row.speed;p.course=row.course;p.altitude=row.altitude;
   p.symbol=char(row.symbol);p.table=char(row.table);p.history=row.history;p.restored=true;p.utc=row.utc;p.seen=millis();p.ageOffset=(now-row.utc)*1000UL+999;
   if(!aprsGeo(p)||(aprsWatchIndex(p.call)<0&&!aprsEligible(p)))continue;
   cacheRestoreEligible++;
   uint32_t rev=aprsRevision.load();aprsStore(p);if(aprsRevision.load()!=rev)cacheRestored++;
  }
 }
 xSemaphoreGive(aprsConfigLock);
 cacheStatus="RESTORE_CHECKED";
}
static bool cacheSave(uint32_t now,uint32_t scope){
 memset(&cacheWrite,0,sizeof(cacheWrite));cacheWrite.magic=cacheMagic;cacheWrite.schema=cacheSchema;
 cacheWrite.sequence=cacheSequence+1;cacheWrite.scope=scope;cacheWrite.savedAt=now;
 xSemaphoreTake(aprsConfigLock,portMAX_DELAY);
 if(aprsCall.length()&&cacheConfigScopeLocked()==scope){
  // Watched stations first, then eligible local stations; no duplicates.
  for(int pass=0;pass<2;pass++)for(auto p:aprsStations){
   int watched=aprsWatchIndex(p.call);
   if((pass==0)!=(watched>=0)||!aprsFresh(p)||!p.utc||p.utc>now||now-p.utc>=1800||!aprsGeo(p)||(watched<0&&!aprsEligible(p)))continue;
   if(cacheWrite.count>=64)break;
   auto& row=cacheWrite.rows[cacheWrite.count++];strlcpy(row.call,p.call,sizeof(row.call));row.utc=p.utc;row.lat=p.lat;row.lon=p.lon;
   row.speed=isfinite(p.speed)?p.speed:NAN;row.course=isfinite(p.course)?p.course:NAN;row.altitude=isfinite(p.altitude)?p.altitude:NAN;
   row.history=p.history?1:0;row.symbol=uint8_t(p.symbol);row.table=uint8_t(p.table);row.watchSlot=watched>=0?watched+1:0;
  }
 }
 cacheLastRevision=aprsRevision.load();
 xSemaphoreGive(aprsConfigLock);
 if(!cacheWrite.count){cacheStatus="NO_FRESH_DATA";return true;}
 uint32_t payload=cacheDataCrc(cacheWrite);
 if(cacheHavePayload&&payload==cachePayloadCrc){cacheStatus="UNCHANGED";return true;}
 File dir=SD.open(cacheDir,FILE_READ);
 if(dir){bool isdir=dir.isDirectory();dir.close();if(!isdir){cacheStatus="PATH_CONFLICT";return false;}}
 else if(!SD.mkdir(cacheDir)){cacheStatus="MKDIR_FAILED";return false;}
 if(storageFree()<65536ULL+sizeof(CacheImage)){cacheStatus="FREE_SPACE";return false;}
 int target=cacheActive==0?1:0;
 // Only the inactive reserved slot is opened for replacement. Power loss may
 // invalidate it, but the previously verified slot is not modified.
 File f=SD.open(cachePaths[target],FILE_WRITE);
 if(!f){cacheStatus="OPEN_FAILED";return false;}
 cacheWrite.crc=cacheCrc(&cacheWrite,offsetof(CacheImage,crc));
 size_t n=f.write(reinterpret_cast<const uint8_t*>(&cacheWrite),sizeof(cacheWrite));f.flush();f.close();
 cacheSlotValid[target]=cacheReadSlot(target,cacheRead[target]);
 if(n!=sizeof(cacheWrite)||!cacheSlotValid[target]||memcmp(&cacheWrite,&cacheRead[target],sizeof(cacheWrite))){cacheStatus="WRITE_VERIFY_FAILED";return false;}
 cacheActive=target;cacheSequence=cacheWrite.sequence;cachePayloadCrc=payload;cacheHavePayload=true;
 cacheSaved=cacheWrite.count;cacheWrites++;cacheLastWrite=millis();storageUsedBytes=SD.usedBytes();cacheStatus="SAVED_OK";return true;
}
static void cacheService(bool force=false){
 if(!storageMounted){cacheStatus="UNMOUNTED";return;}
 if(!storageVerified){cacheStatus="STORAGE_NOT_VERIFIED";return;}
 if(!aprsConfigLock)return;
 uint32_t now=aprsUtc();if(!now){cacheStatus="WAIT_CLOCK";return;}
 uint32_t scope=cacheConfigScope();
 if(!cacheLoaded||scope!=cacheScope)cacheLoad(now,scope);
 uint32_t ms=millis();
 if(cacheAttempted&&ms-cacheLastAttempt<(force?60000UL:300000UL))return;
 // Do not wear the card even on repeated remounts or diagnostic commands.
 if(cacheWrites&&ms-cacheLastWrite<60000UL)return;
 cacheAttempted=true;cacheLastAttempt=ms;
 cacheSave(now,scope);
}
static String cacheDiagnostics(){
 String h="CACHE_SD_STATUS="+cacheStatus+"\nCACHE_SD_CLOCK_SYNC="+String(aprsUtc()?1:0)+"\nCACHE_SD_SLOT_A="+String(cacheSlotValid[0]?1:0)+"\nCACHE_SD_SLOT_B="+String(cacheSlotValid[1]?1:0);
 h+="\nCACHE_SD_SEQUENCE="+String(cacheSequence)+"\nCACHE_SD_SAVED="+String(cacheSaved)+"\nCACHE_SD_RESTORE_ELIGIBLE="+String(cacheRestoreEligible)+"\nCACHE_SD_RESTORED="+String(cacheRestored)+"\nCACHE_SD_EXPIRED_OR_INVALID="+String(cacheExpired)+"\nCACHE_SD_WRITES="+String(cacheWrites);
 return h;
}
