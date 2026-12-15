#pragma once
#include "Video.h"

namespace gsc { namespace skin {
// Window coordinates include a four-pixel shadow. The backing store must
// fit inside the idle DMA buffer on both panels.
constexpr int X=104, Y=96, W=432, H=288, SHADOW=4;
extern int window_y;
constexpr int BLACK=15, WHITE=0, FACE=2;
inline uint8_t *pixel(int x, int y) {
  return video_buffer() + (window_y+y)*OUT_W + X+x;
}
void fill(int x,int y,int w,int h,int color);
void box(int x,int y,int w,int h,int color=BLACK);
void text(int x,int y,const char *s,int ink=BLACK,int scale=2);
void center(int x,int y,const char *s,int ink=BLACK,int scale=2);
void window();
void monitor();
void button(int x,int y,int w,const char *name,bool selected);
} }
