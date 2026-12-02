#pragma once
#include <stdint.h>
namespace mp_screensaver {
enum class Origin:uint8_t { Reader, Panel };
enum class PanelMode:uint8_t { Last, Custom, Builtin };
enum class Image:uint8_t { Last, Cover, Custom, Builtin };
// Availability means image fully validated and prepared, not just file exists.
// If display or persistence is unsafe, refuse power-off independently of choice.
inline Image choose(Origin origin,PanelMode mode,bool coverReady,bool customReady){
 if(origin==Origin::Reader)return coverReady?Image::Cover:Image::Last;
 switch(mode){
  case PanelMode::Custom:return customReady?Image::Custom:Image::Last;
  case PanelMode::Builtin:return Image::Builtin;
  default:return Image::Last;
 }
}
inline bool mayPowerOff(bool dataSaved,bool transferIdle,bool displayComplete){
 return dataSaved&&transferIdle&&displayComplete;
}
}
