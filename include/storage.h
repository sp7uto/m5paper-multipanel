#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>

// M5Paper v1.1: SD and IT8951 share SCK=14, MISO=13, MOSI=12;
// SD CS=4, IT8951 CS=15. Run all SD operations on the main UI task,
// outside display transactions. Never format on mount failure.
static bool storageMounted=false,storageVerified=false;
static uint64_t storageCardBytes=0,storageTotalBytes=0,storageUsedBytes=0;
static String storageStatus="NOT_TESTED",storageType="UNKNOWN";
static constexpr const char* storageDir="/multipanel";
static constexpr const char* storageFile="/multipanel/storage-test.txt";
static constexpr const char* storagePayload="MultiPanel storage test v1\n";
static void storageResetState(const char* status){
 storageMounted=false;storageVerified=false;storageCardBytes=0;storageTotalBytes=0;storageUsedBytes=0;
 storageType="UNKNOWN";storageStatus=status;
}
static void storageInit(bool initialize=true){
 if(storageMounted)return;
 storageResetState("MOUNTING");
 pinMode(4,OUTPUT);digitalWrite(4,HIGH);
 pinMode(15,OUTPUT);digitalWrite(15,HIGH);
 SPI.begin(14,13,12,4);
 if(!SD.begin(4,SPI,4000000,"/sd",5,false)){storageStatus="MOUNT_FAILED";return;}
 if(SD.cardType()==CARD_NONE){SD.end();storageStatus="NO_CARD";return;}
 storageMounted=true;
 storageType=SD.cardType()==CARD_SDHC?"SDHC/SDXC":SD.cardType()==CARD_SD?"SDSC":SD.cardType()==CARD_MMC?"MMC":"UNKNOWN";
 storageCardBytes=SD.cardSize();storageTotalBytes=SD.totalBytes();storageUsedBytes=SD.usedBytes();
 if(!initialize&&!SD.exists(storageFile)){storageStatus="TEST_FILE_MISSING";return;}
 if(!SD.exists(storageDir)&&!SD.mkdir(storageDir)){storageStatus="MKDIR_FAILED";return;}
 if(!SD.exists(storageFile)){
  File f=SD.open(storageFile,FILE_WRITE);
  if(!f){storageStatus="OPEN_WRITE_FAILED";return;}
  size_t n=f.print(storagePayload);f.flush();f.close();
  if(n!=strlen(storagePayload)){storageStatus="WRITE_FAILED";return;}
 }
 File f=SD.open(storageFile,FILE_READ);
 if(!f){storageStatus="OPEN_READ_FAILED";return;}
 bool ok=!f.isDirectory()&&f.size()==strlen(storagePayload);
 for(size_t n=0;ok&&n<strlen(storagePayload);n++)ok=f.read()==storagePayload[n];
 f.close();
 storageVerified=ok;
 storageStatus=ok?"READBACK_OK":"TEST_FILE_MISMATCH";
 storageUsedBytes=SD.usedBytes();
}
// SD.end() releases SD/VFS, not the shared SPI bus used by IT8951.
// All files must be closed and all SD I/O idle before this call.
static bool storageUnmount(){
 if(!storageMounted)return true;
 SD.end();
 bool ok=SD.cardType()==CARD_NONE;
 storageResetState(ok?"UNMOUNTED":"UNMOUNT_FAILED");
 return ok;
}
static String storageMiB(uint64_t bytes){return String((unsigned long)(bytes/1048576ULL));}
static uint64_t storageFree(){return storageTotalBytes>=storageUsedBytes?storageTotalBytes-storageUsedBytes:0;}
