#pragma once
namespace mp_reader_ui {
constexpr int MarkInset=16,MarkWidth=18,MarkHeight=30,MarkTop=10,MarkClearance=6;
constexpr int Gutter=MarkInset+MarkWidth+MarkClearance;
constexpr int NormalMarkTop=77,NormalMarkHeight=18,NormalPathX=180;
constexpr int normalPathWidth(int width){return width-Gutter-NormalPathX;}
static inline bool nativeAscii(const char* label){
 for(;*label;label++){unsigned char c=static_cast<unsigned char>(*label);if(c<32||c>126)return false;}
 return true;
}
constexpr int rightMargin(int margin,bool full){return full&&margin<Gutter?Gutter:margin;}
constexpr int textWidth(int width,int margin,bool full){return width-margin-rightMargin(margin,full);}
constexpr int markX(int width){return width-MarkInset-MarkWidth;}
}
