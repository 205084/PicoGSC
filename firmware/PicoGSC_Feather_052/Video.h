#pragma once
#include "Config.h"

namespace gsc {
enum ScreenState { SCR_NONE, SCR_NOSIG, SCR_LIVE, SCR_TEST };
enum Color { C_GREEN=16, C_RED, C_YELLOW, C_BOX };
struct VideoSettings {
  // CL1 latches the preceding line. Both tested panels use rotation +1.
  int contrast = 0;
  int bw_cut = 0, lower_offset = 0, frame_offset = 1;
  bool nib_hi_first = true, half_swap = true, bit_msb_left = false, mono_invert = false;
  uint8_t tint = DEFAULT_TINT, filter_mode = DEFAULT_FILTER;
};
extern VideoSettings video;
extern ScreenState screen;
extern bool history_valid;
extern bool show_status;
extern unsigned y_offset;
inline bool native_output() { return y_offset == 0; }
bool switch_output(bool native);
const char *tone_name();
constexpr int TONE_COUNT = 12;
uint8_t *video_buffer();
void begin_video();
void update_video();
void draw_statusbar(const char *text, uint8_t color);
void draw_nosignal();
void draw_testpattern();
void draw_snapshot();
void render_rows(int first, int end);
void blit_frame();
void compare_reference(uint32_t *delta);
size_t filter_bytes();

} // namespace gsc
