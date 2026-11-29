#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>
#include "AprsKiss.h"

class AprsBle {
  NimBLEClient* client=nullptr;
  NimBLERemoteCharacteristic* tx=nullptr;
  aprskiss::Decoder decoder;
  SemaphoreHandle_t mutex=nullptr;
  std::string latest;
  std::atomic<unsigned> count{0};
  std::atomic<bool> wanted{false},ready{false};
  std::atomic<int> state{0};
  static void work(void* arg){static_cast<AprsBle*>(arg)->run();}
  void run(){
    NimBLEDevice::init("MultiPanel");
    NimBLEDevice::setMTU(517);
    ready=true;
    for(;;){
      if(!wanted){
        if(client&&client->isConnected())client->disconnect();
        state=0;
      }else if(!client||!client->isConnected()){
        state=1;
        auto scan=NimBLEDevice::getScan();
        scan->setActiveScan(true);
        auto results=scan->start(4,false);
        for(int i=0;i<results.getCount()&&wanted;i++){
          auto dev=results.getDevice(i);
          if(!dev.isAdvertisingService(NimBLEUUID("00000001-ba2a-46c9-ae49-01b0961f68bb")))continue;
          if(!client)client=NimBLEDevice::createClient();
          if(!client->connect(&dev))continue;
          auto svc=client->getService("00000001-ba2a-46c9-ae49-01b0961f68bb");
          if(svc){
            auto rx=svc->getCharacteristic("00000003-ba2a-46c9-ae49-01b0961f68bb");
            tx=svc->getCharacteristic("00000002-ba2a-46c9-ae49-01b0961f68bb");
            decoder.reset();
            if(rx&&rx->canNotify()&&rx->subscribe(true,[this](NimBLERemoteCharacteristic*,uint8_t* data,size_t len,bool){
              decoder.feed(data,len,[this](const uint8_t* p,size_t n){
                std::string s;if(!aprskiss::decodeUi(p,n,s))return;
                if(xSemaphoreTake(mutex,pdMS_TO_TICKS(10))==pdTRUE){latest=s;count++;xSemaphoreGive(mutex);}
              });
            })){state=2;break;}
          }
          client->disconnect();tx=nullptr;
        }
        scan->clearResults();
        if(state!=2)state=3;
      }
      vTaskDelay(pdMS_TO_TICKS(state==3?3000:200));
    }
  }
public:
  bool begin(){
    if(mutex)return true;
    mutex=xSemaphoreCreateMutex();if(!mutex)return false;
    if(xTaskCreate(work,"aprs-ble",8192,this,1,nullptr)!=pdPASS){vSemaphoreDelete(mutex);mutex=nullptr;return false;}
    return true;
  }
  void enable(bool enabled){wanted=enabled;}
  bool enabled()const{return wanted;}
  int status()const{return state;}
  unsigned packets()const{return count;}
  std::string last(){
    std::string s;if(mutex&&xSemaphoreTake(mutex,pdMS_TO_TICKS(20))==pdTRUE){s=latest;xSemaphoreGive(mutex);}return s;
  }
};
