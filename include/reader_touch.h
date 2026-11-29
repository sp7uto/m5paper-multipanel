#pragma once
// Reader touch zones use current logical display dimensions, never raw sensor
// coordinates or global orientation. Call only after explicit controls/links.
namespace mp_reader_touch {
enum class Action { None, Previous, Next, Controls };
constexpr Action zone(int x,int y,int width,int height,bool full,int viewHeight){
 return width<=0||height<=0||x<0||x>=width||y<0||y>=height||
        (!full&&(y<96||y-96>=viewHeight)) ? Action::None :
        x<width/4 ? Action::Previous :
        x>=width-width/4 ? Action::Next :
        full ? Action::Controls : Action::None;
}
}
