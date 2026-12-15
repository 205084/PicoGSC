#pragma once
#include "Config.h"

namespace gsc {
enum PanelId { PANEL_UNKNOWN = 0, PANEL_PB180 = 1, PANEL_PB145B = 2 };

struct PanelProfile {
  PanelId  id;
  const char *name;
  uint16_t lines_per_frame;
  uint16_t line_bytes;
  uint32_t frame_bytes;
  uint8_t  bpp;
};

constexpr PanelProfile PB180  = {PANEL_PB180, "PB180 4bpp", 400, 320, 128000, 4};
constexpr PanelProfile PB145B = {PANEL_PB145B, "PB145B 1bpp dual", 200, 160, 32000, 1};
constexpr uint32_t BUF_WORDS = PB180.frame_bytes / sizeof(uint32_t);
constexpr bool fits(const PanelProfile &p) {
  return p.lines_per_frame % 2 == 0 && p.line_bytes % 4 == 0 &&
         p.lines_per_frame * p.line_bytes == p.frame_bytes && p.frame_bytes <= BUF_WORDS * 4;
}
static_assert(fits(PB180) && fits(PB145B), "Invalid DMA geometry");
extern const PanelProfile *prof;
extern int forced_profile;
extern float last_rate;
bool detect_panel(bool verbose);
bool signal_present();
void prepare_input();

} // namespace gsc
