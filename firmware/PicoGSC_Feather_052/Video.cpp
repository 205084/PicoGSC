#include "Video.h"
#include "Capture.h"
#include <Adafruit_dvhstx.h>
#include "NativeTiming.h"
#include <string.h>

namespace gsc {
VideoSettings video;
ScreenState screen = SCR_NONE;
bool history_valid = false;
DVHSTX8 display(ADAFRUIT_FEATHER_RP2350_CFG, DVHSTX_RESOLUTION_640x480);
static uint8_t *dvi_fb = nullptr;
bool show_status = true;
uint8_t *video_buffer() { return dvi_fb; }
static inline void pal_set(uint8_t idx, uint8_t r, uint8_t g, uint8_t b) {
  display.setColor(idx, r, g, b);
}

// F1/F2 store a pending direction in the palette bank. For F3 the low
// nibble stores the latest raw sample and banks 32/48 display it +/-1.
static uint8_t gray_step[64][16];
static void build_steps() {
  for (int prev = 0; prev<64; ++prev) {
    for (int v = 0; v<16; ++v) {
      int old = prev&15, d = v-old;
      int flag = d>0 ? 32 : 48;
      bool pending = (prev&48) == flag;
      bool small = d && d >= -video.filter_mode && d <= video.filter_mode;
      bool valid = prev<16 || prev >= 32;
      if (video.filter_mode == 3) {
        gray_step[prev][v] = (valid && (d == 2 || d == -2)) ? (flag | v) : v;
        continue;
      }
      gray_step[prev][v] = (valid && old>0 && old<15 && small && !pending && v>0 && v<15)
                         ? (flag | old) : v;
    }
  }
}

struct Tone { const char *name; uint8_t r,g,b; };
static constexpr Tone tones[] = {
  {"Neutral",255,255,255}, {"Warm",255,254,240}, {"Cream",255,251,217},
  {"Warm Sage",251,255,238}, {"Ivory",255,249,230}, {"Mint",232,255,237},
  {"Soft Blue",227,242,255}, {"Lavender",241,233,255}, {"Rose",255,232,231},
  {"Amber",255,186,78}, {"Phosphor",128,255,151}, {"Ice",204,253,255}
};
static_assert(sizeof(tones)/sizeof(tones[0])==TONE_COUNT,"Tone count");
static_assert(DEFAULT_TINT<TONE_COUNT,"Invalid default tint");
const char *tone_name() { return tones[video.tint].name; }
unsigned y_offset=40;

bool switch_output(bool native) {
  if (native_output()==native) return true;
#if PICOGSC_NATIVE_TIMING
  if (!timing::apply(display,native)) return false;
  y_offset=native?0:40;
  history_valid=false;
  return true;
#else
  return false;
#endif
}

static void init_palette() {
  const Tone &t=tones[video.tint];
  for (int i = 0; i<16; ++i) {
    for (int bank = 0; bank <= 48; bank+=16) {
      if (bank == 16) continue;
      int shade = i;
      if (video.filter_mode == 3 && bank == 32 && i>0) --shade;
      if (video.filter_mode == 3 && bank == 48 && i<15) ++shade;
      // Smooth S-curve. Only palette changes pay this cost.
      // Endpoints stay fixed and the slope stays nonnegative.
      int x=15-shade;
      int delta=34*video.contrast*x*(15-x)*(2*x-15);
      int g=x*17 + (delta+(delta<0?-11250:11250))/22500;
      pal_set(bank+i,(g*t.r+127)/255,(g*t.g+127)/255,(g*t.b+127)/255);
    }
  }
  pal_set(C_GREEN, 40, 200, 40);
  pal_set(C_RED, 220, 50, 50);
  pal_set(C_YELLOW, 220, 200, 40);
  pal_set(C_BOX, 35, 35, 35);
}

static uint16_t byte_lut[256];

static void rebuild_byte_lut() {
  for (int b = 0; b < 256; b++) {
    uint8_t p1 = video.nib_hi_first ? (b >> 4) : (b & 0x0F);
    uint8_t p2 = video.nib_hi_first ? (b & 0x0F) : (b >> 4);
    if (video.bw_cut) {
      p1 = p1 >= video.bw_cut ? 15 : 0;
      p2 = p2 >= video.bw_cut ? 15 : 0;
    }
    byte_lut[b] = (uint16_t)p1 | ((uint16_t)p2 << 8);
  }
}

static inline void blit_4bpp_line(int y) {
  const uint8_t *src = (const uint8_t *)framebuf + (uint32_t)y * 320u;
  int yd = (y + video.frame_offset) % 400;
  if (yd < 0) yd += 400;
  uint16_t *dst = (uint16_t *)(dvi_fb + (uint32_t)(yd + y_offset) * OUT_W);
  if (!video.filter_mode || video.bw_cut || !history_valid) {
    for (int x = 0; x < 320; x++) *dst++ = byte_lut[*src++];
    return;
  }
  for (int x = 0; x<320; ++x) {
    uint16_t now = byte_lut[src[x]], prev = dst[x];
    if (now == prev) continue;
    uint8_t lo = gray_step[prev&63][now&15];
    uint8_t hi = gray_step[(prev>>8)&63][now>>8];
    dst[x] = lo | (uint16_t(hi)<<8);
  }
}

static uint32_t nib_lut[16];

static void rebuild_nibble_lut() {
  const uint8_t on = video.mono_invert ? 0 : 15;
  const uint8_t off = video.mono_invert ? 15 : 0;
  for (int n = 0; n < 16; n++) {
    uint32_t w = 0;
    for (int i = 0; i < 4; i++) {
      int k = video.bit_msb_left ? (3 - i) : i;
      uint32_t px = ((n >> k) & 1) ? on : off;
      w |= px << (8 * i);
    }
    nib_lut[n] = w;
  }
}

static inline void blit_dual1_line(int y) {
  const uint8_t *src = (const uint8_t *)framebuf + (uint32_t)y * 160u;
  int yu = (y + video.frame_offset) % 200;
  int yl = (y + video.frame_offset + video.lower_offset) % 200;
  if (yu < 0) yu += 200;
  if (yl < 0) yl += 200;
  uint32_t *dstU = (uint32_t *)(dvi_fb + (uint32_t)(yu + y_offset) * OUT_W);
  uint32_t *dstL = (uint32_t *)(dvi_fb + (uint32_t)(yl + 200 + y_offset) * OUT_W);
  for (int x = 0; x < 160; x++) {
    uint8_t b = *src++;
    uint8_t nU = video.half_swap ? (b & 0x0F) : (b >> 4);
    uint8_t nL = video.half_swap ? (b >> 4)   : (b & 0x0F);
    *dstU++ = nib_lut[nU];
    *dstL++ = nib_lut[nL];
  }
}

void render_rows(int first, int end) {
  if (prof->id == PANEL_PB145B) {
    for (int y = first; y<end; ++y) blit_dual1_line(y);
  } else {
    for (int y = first; y<end; ++y) blit_4bpp_line(y);
  }
}

void blit_frame() { render_rows(0, prof->lines_per_frame); }
size_t filter_bytes() { return sizeof(gray_step); }

void compare_reference(uint32_t *delta) {
  const uint8_t *raw = (const uint8_t*)framebuf;
  for (int y = 0;y<400;++y) {
    int row = (y+video.frame_offset+400)%400;
    const uint8_t *ref = dvi_fb+(y_offset+row)*OUT_W;
    for (int x = 0;x<640;x+=2) {
      uint16_t pair = byte_lut[*raw++];
      ++delta[abs(int(pair&15)-int(ref[x]))];
      ++delta[abs(int(pair>>8)-int(ref[x+1]))];
    }
  }
}

void draw_snapshot() {
  display.fillScreen(15);
  blit_frame();
  draw_statusbar("STILL | f capture again | g live", C_GREEN);
  screen = SCR_NONE;
}

void draw_statusbar(const char *txt, uint8_t color) {
  if (native_output()) return;
  display.fillRect(0, OUT_H - 14, OUT_W, 14, 15);
  display.setTextColor(color);
  display.setTextSize(1);
  display.setCursor(4, OUT_H - 11);
  display.print(txt);
}

void draw_testpattern() {
  display.fillScreen(15);
  for (int i = 0; i < 16; i++)
    display.fillRect(i * 40, y_offset, 40, 160, i);
  for (int i = 0; i < 16; ++i)
    display.fillRect(i * 40, y_offset + 200, 40, 160, 15 - i);
  draw_statusbar("TEST | GP20 or M: Menu | j: Start DMA", C_YELLOW);
  screen = SCR_TEST;
}

void update_video() {
  history_valid = false;
  build_steps();
  init_palette();
  rebuild_nibble_lut();
  rebuild_byte_lut();
}

void begin_video() {
  if (!display.begin()) {
    pinMode(LED_BUILTIN, OUTPUT);
    for (;;) {
      Serial.println("display.begin() failed (check memory and resolution)");
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      delay(500);
    }
  }
  dvi_fb = display.getBuffer();
  if (!dvi_fb) { for (;;) { Serial.println("Missing frame buffer"); delay(1000); } }
  update_video();
  draw_testpattern();
}

} // namespace gsc
