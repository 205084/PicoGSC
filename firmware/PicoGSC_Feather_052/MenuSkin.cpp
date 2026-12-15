#include "Stream.h"
#include "MenuSkin.h"
#include <string.h>

namespace gsc { namespace skin {
int window_y=Y;
// Original compact proportional bitmap alphabet. Each column runs top down.
struct Glyph { char key; uint8_t col[5]; };
static const Glyph glyphs[] = {
  {'A',{126,9,9,9,126}}, {'B',{127,73,73,73,54}}, {'C',{62,65,65,65,34}},
  {'D',{127,65,65,34,28}}, {'E',{127,73,73,73,65}}, {'F',{127,9,9,9,1}},
  {'G',{62,65,73,73,122}}, {'H',{127,8,8,8,127}}, {'I',{65,127,65}},
  {'J',{32,64,64,63}}, {'K',{127,8,20,34,65}}, {'L',{127,64,64,64}},
  {'M',{127,2,12,2,127}}, {'N',{127,4,8,16,127}}, {'O',{62,65,65,65,62}},
  {'P',{127,9,9,9,6}}, {'Q',{62,65,81,33,94}}, {'R',{127,9,25,41,70}},
  {'S',{38,73,73,73,50}}, {'T',{1,1,127,1,1}}, {'U',{63,64,64,64,63}},
  {'V',{31,32,64,32,31}}, {'W',{127,32,24,32,127}}, {'X',{99,20,8,20,99}},
  {'Y',{7,8,112,8,7}}, {'Z',{97,81,73,69,67}},
  {'a',{32,84,84,120}}, {'b',{127,68,68,56}}, {'c',{56,68,68,68}},
  {'d',{56,68,68,127}}, {'e',{56,84,84,24}}, {'f',{4,126,5,1}},
  {'g',{24,164,164,124}}, {'h',{127,4,4,120}}, {'i',{125}}, {'j',{128,125}},
  {'k',{127,16,40,68}}, {'l',{127}}, {'m',{124,4,120,4,120}},
  {'n',{124,4,4,120}}, {'o',{56,68,68,56}}, {'p',{252,36,36,24}},
  {'q',{24,36,36,252}}, {'r',{124,8,4,4}}, {'s',{72,84,84,36}},
  {'t',{4,63,68,64}}, {'u',{60,64,64,124}}, {'v',{28,32,64,32,28}},
  {'w',{60,64,48,64,60}}, {'x',{68,40,16,40,68}}, {'y',{28,160,160,124}},
  {'z',{100,84,76,68}}, {'0',{62,65,65,62}}, {'1',{66,127,64}},
  {'2',{98,81,73,70}}, {'3',{34,65,73,54}}, {'4',{24,20,18,127,16}},
  {'5',{39,69,69,57}}, {'6',{62,73,73,50}}, {'7',{1,113,9,7}},
  {'8',{54,73,73,54}}, {'9',{38,73,73,62}},
  {'+',{8,8,62,8,8}}, {'-',{8,8,8,8}}, {'.',{96}}, {'/',{96,24,6,1}},
  {':',{54}}, {'<',{8,20,34}}, {'>',{34,20,8}}, {'?',{2,1,81,9,6}}, {' ',{}}
};
static int print_at(int x,int y,const char *s,int ink,int scale) {
  int pen=x;
  while (*s) {
    for (auto &g : glyphs) if (g.key==*s) {
      if (*s==' ') pen+=2*scale;
      for (uint8_t c : g.col) {
        if (!c) break;
        if (ink>=0) for (int bit=0;bit<8;++bit)
          if (c & (1u<<bit)) fill(pen,y+bit*scale,scale,scale,ink);
        pen+=scale;
      }
      break;
    }
    pen+=scale;
    ++s;
  }
  return pen-x-scale;
}
void text(int x,int y,const char *s,int ink,int scale) { print_at(x,y,s,ink,scale); }
void center(int x,int y,const char *s,int ink,int scale) {
  text(x-print_at(0,0,s,-1,scale)/2,y,s,ink,scale);
}
void fill(int x,int y,int w,int h,int color) {
  if (x<0 || y<0 || x+w>W+SHADOW || y+h>H+SHADOW) return;
  for (int r=0;r<h;++r) memset(pixel(x,y+r),color,w);
}
void box(int x,int y,int w,int h,int color) {
  fill(x,y,w,1,color); fill(x,y+h-1,w,1,color);
  fill(x,y,1,h,color); fill(x+w-1,y,1,h,color);
}
void window() {
  fill(4,4,W,H,BLACK);
  fill(0,0,W,H,FACE); box(0,0,W,H);
  box(1,1,W-2,H-2,WHITE);
  fill(2,H-3,W-4,1,9); fill(W-3,2,1,H-4,9);
  for(int y=6;y<24;y+=3) {
    fill(7,y,W-14,1,10); fill(7,y+1,W-14,1,WHITE);
  }
  fill(11,4,23,21,FACE); box(14,7,16,16); box(15,8,14,14,WHITE);
  fill(152,3,128,23,FACE);
  center(216,7,"PicoGSC",BLACK,2); center(217,7,"PicoGSC",BLACK,2);
  fill(1,28,W-2,1,BLACK); fill(1,29,W-2,1,WHITE);
}
void monitor() {
  fill(22,52,68,51,BLACK); fill(24,54,64,47,WHITE);
  fill(28,58,56,35,BLACK); fill(30,60,52,31,WHITE);
  fill(44,68,3,6,BLACK); fill(65,68,3,6,BLACK);
  fill(54,69,2,9,BLACK); fill(51,76,4,2,BLACK);
  fill(45,80,3,3,BLACK); fill(64,80,3,3,BLACK); fill(48,83,16,2,BLACK);
  fill(74,96,7,2,BLACK); fill(46,103,20,5,BLACK); fill(34,108,44,2,BLACK);
  for (int i=0;i<16;++i) fill(16+5*i,167,5,16,i);
  box(15,166,82,18);
}
void button(int x,int y,int w,const char *name,bool selected) {
  int bg=selected?BLACK:WHITE, fg=selected?WHITE:BLACK;
  fill(x+3,y,w-6,26,BLACK); fill(x,y+3,w,20,BLACK);
  fill(x+1,y+1,w-2,24,BLACK); fill(x+4,y+1,w-8,24,bg);
  fill(x+1,y+4,w-2,18,bg); fill(x+2,y+2,w-4,22,bg);
  center(x+w/2,y+6,name,fg);
}
} }

namespace gsc {
void draw_nosignal() {
  using namespace skin;
  screen=SCR_NOSIG;
  history_valid=false;
  window_y=56+y_offset;
  uint8_t *fb=video_buffer();
  for (int y=0;y<480;++y) {
    for (int x=0;x<640;++x)
      fb[y*640+x]=((x^y)&1)?5:9;
  }
  window();
  fill(12,40,408,188,WHITE); box(12,40,408,188);
  // A compact Macintosh with a missing-disk question mark.
  fill(36,64,94,129,BLACK);
  fill(33,61,93,129,FACE); box(33,61,93,129);
  box(34,62,91,127,WHITE);
  fill(39,190,81,6,BLACK); fill(40,190,79,4,8);
  fill(42,72,75,63,10); fill(44,74,73,61,WHITE);
  fill(46,76,68,56,BLACK);
  const uint8_t question[]={62,99,99,3,6,12,24,24,0,24,24};
  for (int y=0;y<11;++y) for(int x=0;x<7;++x)
    if (question[y]&(64>>x)) fill(66+x*4,82+y*4,4,4,WHITE);
  fill(73,154,42,4,BLACK); fill(73,158,42,1,WHITE);
  fill(43,168,10,9,WHITE); box(43,168,10,9);
  fill(46,171,4,3,BLACK); fill(104,168,9,3,9);
  center(81,205,"PowerBook input",BLACK,1);
  text(153,58,"No Signal",BLACK,3);
  fill(154,90,244,1,BLACK);
  text(154,104,"Check PowerBook power");
  text(154,127,"and the display cable.");
  text(154,159,is_live()?"Waiting for video...":"Preview only");
  text(154,190,native_output()?"DVI   640 x 400":"DVI   640 x 480");
  center(216,239,"Menu   GP20   /   Serial   M");
  center(216,263,"INVENEXUS  /  Jan-Enrico Pabst",BLACK,2);
}
}
