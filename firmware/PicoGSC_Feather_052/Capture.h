#pragma once
#include "Profiles.h"

namespace gsc {
extern uint32_t framebuf[BUF_WORDS];
extern uint32_t words_captured;
extern bool last_complete, last_overrun, line_sync, edge_fall;
void setup_capture_hw();
void set_line_sync(bool enabled);
void toggle_edge();
bool capture_frame(uint32_t timeout_ms, bool parallel = false);
float measure_byte_rate();
float edge_hz(uint pin, uint win_ms);
void measure_flm_direct();

} // namespace gsc
