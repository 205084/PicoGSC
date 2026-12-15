#include "Settings.h"
#include "Menu.h"
#include "MenuSkin.h"
#include "Capture.h"
#include "Stream.h"
#include "Worker.h"
#include <string.h>
#include <stdio.h>

namespace gsc {
namespace {
using namespace skin;
constexpr int WIDTH = W+SHADOW, HEIGHT = H+SHADOW;
static_assert(WIDTH*HEIGHT <= sizeof(framebuf), "Menu backing store exceeds capture buffer");
static_assert(X+WIDTH <= OUT_W && Y+HEIGHT <= OUT_H, "Window outside screen");

enum Row { Tint, Contrast, Filter, Threshold, Status, Output, Info, Save, Done, Count };
bool opened=false, editing=false, info=false;
int row=Done;
bool reset_selected=false, confirming=false, yes=false;
const char *notice=nullptr;
VideoSettings saved;
bool saved_status;
bool saved_native=false, original_native=false, preview=false, failed=false;
uint32_t preview_start=0;
unsigned remaining=0;
const char *const filters[]={"Off","F1 Light","F2 Strong","F3 Average"};
bool mono() { return prof->id==PANEL_PB145B; }

// No DMA or worker writes are allowed between saving and restoring the window.
void backdrop(bool save) {
  uint8_t *raw=reinterpret_cast<uint8_t *>(framebuf);
  for (int y=0;y<HEIGHT;++y) {
    auto *line=pixel(0,y);
    if (save) memcpy(raw,line,WIDTH);
    else memcpy(line,raw,WIDTH);
    raw+=WIDTH;
  }
}

void field(int index,const char *label,const char *value) {
  int y=33+index*27;
  bool active=index==row;
  bool change=active && editing;
  if (active && !change) fill(116,y,129,25,BLACK);
  text(122,y+5,label,active && !change?WHITE:BLACK);
  fill(251,y+2,162,25,9);
  fill(249,y,162,25,change?BLACK:WHITE);
  box(249,y,162,25);
  int ink=change?WHITE:BLACK;
  center(330,y+(change && index==Contrast ? 2 : 5),value,ink);
  if (change) {
    text(255,y+5,"<",ink); text(398,y+5,">",ink);
  } else {
    for(int i=0;i<4;i++) fill(396+i,y+11+i,7-2*i,1,BLACK);
  }
}

void paint() {
  window();
  monitor();
  char buf[32];
  center(56,121,screen==SCR_TEST?"Test":screen==SCR_NOSIG?"Offline":mono()?"PB145B":"PB180");
  if (is_live() && screen!=SCR_NOSIG && fps_shown) snprintf(buf,sizeof(buf),"%lu fps",(unsigned long)fps_shown);
  else snprintf(buf,sizeof(buf),"%s",is_live()?"Paused":"Stopped");
  center(56,144,buf);
  center(56,198,FW_VERSION);
  fill(108,40,1,182,9); fill(109,40,1,182,WHITE);
  if (confirming) {
    center(268,65,"Factory reset");
    center(268,105,"Replace saved settings");
    center(268,129,"with defaults?");
    button(118,190,135,"Cancel",!yes);
    button(264,190,145,"Reset",yes);
  } else if (info) {
    text(125,40,"PicoGSC for Feather");
    text(125,69,native_output()?"DVI    640 x 400":"DVI    640 x 480");
    snprintf(buf,sizeof(buf),"Frames   %lu",(unsigned long)frames_ok);
    text(125,98,buf);
    snprintf(buf,sizeof(buf),"Timeouts   %lu",(unsigned long)frames_to);
    text(125,127,buf);
    snprintf(buf,sizeof(buf),"Free heap   %d KiB",int(rp2040.getFreeHeap()/1024));
    text(125,156,buf);
    button(117,192,174,"Factory reset",reset_selected);
    button(303,192,108,"Back",!reset_selected);
  } else {
    field(Tint,"Color",tone_name());
    snprintf(buf,sizeof(buf),"%+d",video.contrast);
    field(Contrast,"Contrast",buf);
    if (row==Contrast && editing) {
      fill(263,80,135,1,WHITE);
      fill(329,78,2,5,WHITE);
      fill(328+video.contrast*13/10,78,5,5,WHITE);
    }
    if (mono()) {
      field(Filter,"Polarity",video.mono_invert?"Inverted":"Normal");
      field(Threshold,"Halves",video.half_swap?"Low top":"High top");
    } else {
      field(Filter,"Gray filter",video.bw_cut?"Off in B/W":filters[video.filter_mode]);
      if (video.bw_cut) snprintf(buf,sizeof(buf),"B/W %d",video.bw_cut);
      else snprintf(buf,sizeof(buf),"Grayscale");
      field(Threshold,"Image mode",buf);
    }
    field(Status,"Status bar",native_output()?"Hidden":show_status?"On":"Off");
    field(Output,"DVI output",native_output()?"640 x 400":"640 x 480");
    button(117,198,73,"Info",row==Info);
    button(197,198,76,"Save",row==Save);
    button(280,198,131,is_live()?"Done":"Start live",row==Done);
  }
  fill(10,230,W-20,1,9); fill(10,231,W-20,1,WHITE);
  if (preview) {
    snprintf(buf,sizeof(buf),"Menu to keep   %u s",remaining);
    center(216,239,buf);
  } else if (failed) center(216,239,"Output unavailable");
  else if (notice) center(216,239,notice);
  else center(216,239,info?"+/- Select    Menu   OK":editing?"+/- Change    Menu   OK":"+/- Select    Menu   OK");
  center(216,263,"INVENEXUS  /  Jan-Enrico Pabst",BLACK,2);
}

void open_window() {
  if (pipeline_fault) return;
  pause_stream();
  // A diagnostic must never export this backup as if it were a raw capture.
  words_captured=0;
  last_complete=false;
  original_native=native_output();
  window_y=56+y_offset;
  notice=nullptr;
  confirming=reset_selected=yes=false;
  preview=failed=false;
  backdrop(true);
  opened=true;
  editing=info=false;
  row=is_live()?Tint:Done;
  paint();
}

void cancel_edit() {
  if (!editing) return;
  if (preview && !switch_output(saved_native)) {
    Serial.println("DVI restore failed. Reset for 640x480.");
    failed=true;
  }
  preview=false;
  video=saved;
  show_status=saved_status;
  update_video();
  editing=false;
}

void close_window() {
  cancel_edit();
  backdrop(false);
  opened=false;
  info=false;
  history_valid=false;
  if (original_native!=native_output()) {
    // Restore the same 400 source rows at the new output origin.
    uint8_t *fb=video_buffer();
    memmove(fb+y_offset*640,fb+(original_native?0:40)*640,640*400);
    if (!native_output()) {
      memset(fb,15,640*40);
      memset(fb+640*440,15,640*40);
    }
    if (screen==SCR_TEST) draw_testpattern();
    if (screen==SCR_NOSIG) draw_nosignal();
  }
  if (is_live() && screen!=SCR_NOSIG) {
    screen=SCR_NONE;
    draw_statusbar("",C_GREEN);
  }
}

int cycle(int v,int d,int n) { return (v+d+n)%n; }

void adjust(int d) {
  notice=nullptr;
  if (confirming) { yes=!yes; paint(); return; }
  if (info) { reset_selected=!reset_selected; paint(); return; }
  if (!editing) {
    do row=cycle(row,-d,Count);
    while ((row==Filter && !mono() && video.bw_cut) || (row==Status && native_output()));
  } else {
    switch (row) {
      case Contrast:
        if ((d>0 && video.contrast<50) || (d<0 && video.contrast>-50))
          video.contrast+=d;
        break;
      case Tint: video.tint=cycle(video.tint,d,TONE_COUNT); break;
      case Filter:
        if (mono()) video.mono_invert=!video.mono_invert;
        else video.filter_mode=cycle(video.filter_mode,d,4);
        break;
      case Threshold:
        if (mono()) video.half_swap=!video.half_swap;
        else video.bw_cut=cycle(video.bw_cut,d,16);
        break;
      case Output:
        failed=!switch_output(!native_output());
        preview=native_output()!=saved_native;
        preview_start=millis();
        remaining=12;
        break;
      case Status: show_status=!show_status; break;
    }
    update_video();
  }
  paint();
}

void accept() {
  if (!opened) { open_window(); return; }
  notice=nullptr;
  if (confirming) {
    if (yes) {
      notice=restore_defaults()?"Defaults saved":"Reset failed";
      Serial.println(notice);
      info=false;
    }
    confirming=reset_selected=yes=false;
  } else if (info) {
    if (reset_selected) { confirming=true; yes=false; }
    else info=false;
  } else if (row==Save && !editing) {
    notice=save_settings()?"Settings saved":"Save failed";
    Serial.println(notice);
  }
  else if (editing) { editing=false; preview=false; failed=false; }
  else if (row==Info) { info=true; reset_selected=false; }
  else if (row==Done) {
    close_window();
    if (!is_live()) { prepare_input(); select_mode(Mode::Continuous); }
    return;
  } else {
    saved_native=native_output();
    saved=video;
    saved_status=show_status;
    editing=true;
  }
  paint();
}

void back() {
  if (!opened) return;
  failed=false;
  notice=nullptr;
  if (confirming) confirming=reset_selected=yes=false;
  else if (editing) cancel_edit();
  else if (info) info=false;
  else { close_window(); return; }
  paint();
}

struct Key {
  unsigned pin;
  bool raw=false, down=false, held=false;
  uint32_t changed=0, pressed=0, repeated=0;
  void sample(uint32_t now) {
    bool low=digitalRead(pin)==LOW;
    if (raw!=low) { raw=low; changed=now; }
    if (raw!=down && now-changed>=DEBOUNCE_MS) {
      down=raw;
      if (down) {
        pressed=repeated=now;
        held=false;
        if (opened && pin!=KEY_MENU) adjust(pin==KEY_PLUS?1:-1);
      } else if (pin==KEY_MENU && !held) accept();
    }
    if (pin!=KEY_MENU && down && raw && opened && editing && row==Contrast &&
        now-pressed>=400 && now-repeated>=70) {
      repeated=now;
      adjust(pin==KEY_PLUS?1:-1);
    }
    if (pin==KEY_MENU && down && raw && !held && now-pressed>=HOLD_MS) {
      held=true;
      if (opened) back();
      else open_window();
    }
  }
};
Key menu_key{KEY_MENU}, plus_key{KEY_PLUS}, minus_key{KEY_MINUS};
} // namespace

void begin_menu() {
  pinMode(KEY_MENU,INPUT_PULLUP);
  pinMode(KEY_PLUS,INPUT_PULLUP);
  if (USE_MINUS_KEY) pinMode(KEY_MINUS,INPUT_PULLUP);
  Serial.println("M Menu/OK | + up | - down | X back");
}

bool menu_open() { return opened; }
void dismiss_menu() { if (opened) close_window(); }

bool menu_command(char command) {
  if (command=='M') accept();
  else if (command=='X') back();
  else if (command=='+' || command=='-') {
    if (opened) adjust(command=='+'?1:-1);
  } else return false;
  return true;
}

void poll_menu() {
  if (pipeline_fault) return;
  uint32_t now=millis();
  if (preview) {
    uint32_t elapsed=now-preview_start;
    if (elapsed>=12000) back();
    else if (remaining!=12-elapsed/1000) { remaining=12-elapsed/1000; paint(); }
  }
  menu_key.sample(now);
  plus_key.sample(now);
  if (USE_MINUS_KEY) minus_key.sample(now);
}
} // namespace gsc
