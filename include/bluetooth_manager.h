#pragma once
#include <Arduino.h>
#include <atomic>
#include <esp32-hal-bt.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include <esp_gap_bt_api.h>
#include <esp_heap_caps.h>

// Use the framework-provided btInUse(); do not define a competing symbol.
// Controller lifecycle is managed by btStart()/btStop().

namespace mp_bt {
constexpr unsigned Limit=32;
enum class State : uint8_t { Idle, Scanning, Done, Cancelled, Error, RestartRequired };
struct Device {
 uint8_t addr[6]{};
 uint8_t type=0;
 int8_t rssi=-127;
 char name[33]{};
};
struct Snapshot {
 State state=State::Idle;
 bool ble=true, full=false;
 unsigned count=0;
 int error=0;
 uint32_t revision=0, freeBefore=0, freeAfter=0;
 Device devices[Limit]{};
};
static Snapshot data;
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static std::atomic<bool> cancel{false};
static std::atomic<int> params{0}, finished{0};
static esp_ble_scan_params_t scanParams{};
static void copy(Snapshot& out){
 portENTER_CRITICAL(&mux);out=data;portEXIT_CRITICAL(&mux);
}
static uint32_t revision(){
 portENTER_CRITICAL(&mux);uint32_t r=data.revision;portEXIT_CRITICAL(&mux);return r;
}
static void remember(const uint8_t* addr,uint8_t type,int8_t rssi,const uint8_t* name,unsigned len){
 char clean[33]{};
 if(name){for(unsigned i=0;i<len&&i<32&&name[i];++i)clean[i]=(name[i]>=32&&name[i]<127)?char(name[i]):'?';}
 portENTER_CRITICAL(&mux);
 unsigned i=0;
 while(i<data.count&&(memcmp(addr,data.devices[i].addr,6)||type!=data.devices[i].type))++i;
 if(i==data.count){
  if(i==Limit){data.full=true;portEXIT_CRITICAL(&mux);return;}
  ++data.count;memcpy(data.devices[i].addr,addr,6);data.devices[i].type=type;
 }
 if(rssi!=-127)data.devices[i].rssi=rssi;
 if(clean[0])memcpy(data.devices[i].name,clean,sizeof(clean));
 portEXIT_CRITICAL(&mux);
}
static void advName(const uint8_t* bytes,unsigned len,const uint8_t*& name,unsigned& n){
 name=nullptr;n=0;
 for(unsigned p=0;p<len;){
  unsigned size=bytes[p++];
  if(!size||size>len-p)break;
  uint8_t type=bytes[p];
  if(type==0x09||(!name&&type==0x08)){name=bytes+p+1;n=size-1;if(type==0x09)return;}
  p+=size;
 }
}
static void bleCallback(esp_gap_ble_cb_event_t event,esp_ble_gap_cb_param_t* p){
 if(event==ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT){params.store(p->scan_param_cmpl.status==ESP_BT_STATUS_SUCCESS?1:-1);return;}
 if(event==ESP_GAP_BLE_SCAN_START_COMPLETE_EVT&&p->scan_start_cmpl.status!=ESP_BT_STATUS_SUCCESS){finished.store(-1);return;}
 if(event==ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT){finished.store(p->scan_stop_cmpl.status==ESP_BT_STATUS_SUCCESS?1:-1);return;}
 if(event!=ESP_GAP_BLE_SCAN_RESULT_EVT)return;
 auto& r=p->scan_rst;
 if(r.search_evt==ESP_GAP_SEARCH_INQ_CMPL_EVT){finished.store(1);return;}
 if(r.search_evt!=ESP_GAP_SEARCH_INQ_RES_EVT)return;
 const uint8_t* name=nullptr;unsigned n=0;
 advName(r.ble_adv,r.adv_data_len,name,n);
 remember(r.bda,uint8_t(r.ble_addr_type),r.rssi,name,n);
}
static void classicCallback(esp_bt_gap_cb_event_t event,esp_bt_gap_cb_param_t* p){
 if(event==ESP_BT_GAP_DISC_STATE_CHANGED_EVT){
  if(p->disc_st_chg.state==ESP_BT_GAP_DISCOVERY_STOPPED)finished.store(1);
  return;
 }
 if(event!=ESP_BT_GAP_DISC_RES_EVT)return;
 const uint8_t* name=nullptr;unsigned n=0;int8_t rssi=-127;
 for(int i=0;i<p->disc_res.num_prop;++i){
  const auto& prop=p->disc_res.prop[i];
  if(!prop.val||prop.len<=0)continue;
  if(prop.type==ESP_BT_GAP_DEV_PROP_RSSI)rssi=*static_cast<const int8_t*>(prop.val);
  if(prop.type==ESP_BT_GAP_DEV_PROP_BDNAME){name=static_cast<const uint8_t*>(prop.val);n=prop.len;}
  else if(prop.type==ESP_BT_GAP_DEV_PROP_EIR&&!name)advName(static_cast<const uint8_t*>(prop.val),prop.len,name,n);
 }
 remember(p->disc_res.bda,0,rssi,name,n);
}
static bool waitFor(std::atomic<int>& flag,uint32_t ms,bool stoppable){
 uint32_t start=millis();
 while(!flag.load()&&millis()-start<ms&&(!stoppable||!cancel.load()))vTaskDelay(pdMS_TO_TICKS(20));
 return flag.load()==1;
}
static void worker(void* arg){
 bool ble=arg!=nullptr;int error=0;bool owns=false,scanning=false;
 // Do not touch a Bluetooth stack owned by any future module.
 if(esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE||
    esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_UNINITIALIZED)error=1;
 else {
  owns=true;
  if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<80*1024)error=2;
  else if(!btStart())error=3;
  else if(esp_bluedroid_init()!=ESP_OK)error=4;
  else if(esp_bluedroid_enable()!=ESP_OK)error=5;
 }
 if(!error&&!cancel.load()){
  if(ble){
   scanParams.scan_type=BLE_SCAN_TYPE_PASSIVE;
   scanParams.own_addr_type=BLE_ADDR_TYPE_PUBLIC;
   scanParams.scan_filter_policy=BLE_SCAN_FILTER_ALLOW_ALL;
   scanParams.scan_interval=0x80;scanParams.scan_window=0x30;
   scanParams.scan_duplicate=BLE_SCAN_DUPLICATE_ENABLE;
   if(esp_ble_gap_register_callback(bleCallback)!=ESP_OK||
      esp_ble_gap_set_scan_params(&scanParams)!=ESP_OK)error=6;
   else if(!waitFor(params,3000,true)&&!cancel.load())error=7;
   else if(!cancel.load()){
    if(esp_ble_gap_start_scanning(5)!=ESP_OK)error=8;else scanning=true;
   }
  }else{
   if(esp_bt_gap_register_callback(classicCallback)!=ESP_OK||
      esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE,ESP_BT_NON_DISCOVERABLE)!=ESP_OK)error=6;
   else if(esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY,4,0)!=ESP_OK)error=8;
   else scanning=true;
  }
 }
 if(scanning&&!waitFor(finished,15000,true)){
  if(!cancel.load())error=9;
  if(!finished.load()){
   if(ble)esp_ble_gap_stop_scanning();else esp_bt_gap_cancel_discovery();
   waitFor(finished,3000,false);
  }
 }
 bool clean=true;
 if(owns){
  if(esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_ENABLED&&esp_bluedroid_disable()!=ESP_OK)clean=false;
  if(esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_INITIALIZED&&esp_bluedroid_deinit()!=ESP_OK)clean=false;
  if(clean&&esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE&&!btStop())clean=false;
  clean=clean&&esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_UNINITIALIZED&&esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_IDLE;
 }
 const uint32_t heap=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 portENTER_CRITICAL(&mux);
 data.error=error;
 data.freeAfter=heap;
 data.state=!clean?State::RestartRequired:error?State::Error:cancel.load()?State::Cancelled:State::Done;
 ++data.revision;
 portEXIT_CRITICAL(&mux);
 Serial.printf("MP_BT_SCAN_DONE error=%d cleanup=%d heap=%lu\n",error,int(clean),(unsigned long)heap);
 vTaskDelete(nullptr);
}
static bool start(bool ble){
 const uint32_t heap=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 portENTER_CRITICAL(&mux);
 if(data.state==State::Scanning||data.state==State::RestartRequired){portEXIT_CRITICAL(&mux);return false;}
 uint32_t rev=data.revision+1;
 data=Snapshot{};data.ble=ble;data.state=State::Scanning;data.revision=rev;
 data.freeBefore=heap;
 cancel.store(false);params.store(0);finished.store(0);
 portEXIT_CRITICAL(&mux);
 if(xTaskCreate(worker,"mp-bt",6144,ble?reinterpret_cast<void*>(1):nullptr,1,nullptr)!=pdPASS){
  portENTER_CRITICAL(&mux);data.state=State::Error;data.error=10;++data.revision;portEXIT_CRITICAL(&mux);return false;
 }
 return true;
}
static void stop(){cancel.store(true);}
}
