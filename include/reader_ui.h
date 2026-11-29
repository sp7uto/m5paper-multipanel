#pragma once
namespace mp_reader_ui {
constexpr int MarkInset=16,MarkWidth=18,MarkHeight=30,MarkTop=10,MarkClearance=6;
constexpr int Gutter=MarkInset+MarkWidth+MarkClearance;
constexpr int rightMargin(int margin,bool full){return full&&margin<Gutter?Gutter:margin;}
constexpr int textWidth(int width,int margin,bool full){return width-margin-rightMargin(margin,full);}
constexpr int markX(int width){return width-MarkInset-MarkWidth;}
}
