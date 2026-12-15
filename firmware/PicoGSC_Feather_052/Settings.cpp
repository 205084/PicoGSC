#include "Settings.h"
#include "Video.h"
#include "Worker.h"
#include <EEPROM.h>
#include <string.h>

namespace gsc {
namespace {
// Explicit wire format, independent of struct padding and compiler ABI.
using Record = uint8_t[16];
uint16_t checksum(const Record &r) {
  uint16_t crc=0xffff;
  for (int i=0;i<14;i++) {
    crc ^= uint16_t(r[i])<<8;
    for (int j=0;j<8;j++)
      crc = (crc&0x8000) ? (crc<<1)^0x1021 : crc<<1;
  }
  return crc;
}
void read_record(Record &r) {
  EEPROM.begin(256);
  for(unsigned i=0;i<sizeof(r);i++) r[i]=EEPROM.read(i);
}
bool valid(const Record &r) {
  return !memcmp(r,"GSC",3) && r[3]==1 && r[4]<TONE_COUNT &&
    r[5]<=100 && r[6]<=3 && r[7]<=15 && r[8]<64 &&
    (r[9]+256*r[10])<400 && r[11]<200 &&
    checksum(r)==(r[14]+256*r[15]);
}
}

void load_settings() {
  Record r;
  read_record(r);
  if (!valid(r) || digitalRead(KEY_MENU)==LOW) {
    Serial.println("Using startup defaults");
    return;
  }
  video.tint=r[4];
  video.contrast=int(r[5])-50;
  video.filter_mode=r[6];
  video.bw_cut=r[7];
  show_status=r[8]&1;
  video.mono_invert=r[8]&4;
  video.half_swap=r[8]&8;
  video.bit_msb_left=r[8]&16;
  video.nib_hi_first=r[8]&32;
  video.frame_offset=r[9]+256*r[10];
  video.lower_offset=r[11];
  if (!switch_output((r[8]&2)!=0)) Serial.println("Using 640x480");
  update_video();
  draw_testpattern();
  Serial.println("Settings loaded");
}

// Called only from Core 0 with capture paused. Arduino-Pico owns the
// launch of loop1, so EEPROM.commit can park the worker during flash I/O.
bool save_settings() {
  if (pipeline_fault || !worker_running()) return false;
  Record r={'G','S','C',1};
  r[4]=video.tint;
  r[5]=video.contrast+50;
  r[6]=video.filter_mode;
  r[7]=video.bw_cut;
  r[8]=show_status | (native_output()<<1) | (video.mono_invert<<2) |
    (video.half_swap<<3) | (video.bit_msb_left<<4) | (video.nib_hi_first<<5);
  r[9]=video.frame_offset&255;
  r[10]=video.frame_offset>>8;
  r[11]=video.lower_offset;
  uint16_t crc=checksum(r);
  r[14]=crc&255;
  r[15]=crc>>8;
  Record check;
  read_record(check);
  if (!memcmp(check,r,sizeof(r))) return true;
  for(unsigned i=0;i<sizeof(r);i++) EEPROM.write(i,r[i]);
  if (!EEPROM.commit()) return false;
  read_record(check);
  return memcmp(check,r,sizeof(r))==0;
}

bool restore_defaults() {
  if (!switch_output(false)) return false;
  video=VideoSettings{};
  show_status=true;
  update_video();
  return save_settings();
}
}
