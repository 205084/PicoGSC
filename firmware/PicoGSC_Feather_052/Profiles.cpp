#include "Profiles.h"
#include "Capture.h"

namespace gsc {
const PanelProfile *prof = &PB180;
int forced_profile = 0;
float last_rate = -1;
static const PanelProfile *const PROFILES[] = {nullptr, &PB180, &PB145B};

bool signal_present() {
  float r = measure_byte_rate();
  if (r > 0.0f) last_rate = r;
  return r > 0.5e6f;
}

static int classify_rate(float bps) {
  if (bps < 0.0f) return 0;
  if (bps > 5.0e6f) return 1;          // PB180: 8,7..13,1 MB/s
  if (bps > 0.8e6f) return 2;          // PB145B: 1,96 MB/s
  return 0;
}

bool detect_panel(bool verbose) {
  if (line_sync) set_line_sync(false);
  words_captured = 0;
  last_complete = false;
  if (forced_profile) {
    prof = PROFILES[forced_profile];
    return true;
  }
  last_rate = measure_byte_rate();

  int idx = classify_rate(last_rate);
  if (verbose) {
    float last_mf = edge_hz(PIN_MF, 300);
    Serial.printf("Detection: data rate %.2f MB/s | M_F %.1f Hz%s\r\n",
      last_rate / 1e6f, last_mf,
      last_mf < 1.0f ? "  (steady signal is normal on PB180)" : "");
    if (idx)
      Serial.printf("  -> Frame rate %.1f Hz at %lu B/Frame\r\n",
        last_rate / (float)PROFILES[idx]->frame_bytes,
        (unsigned long)PROFILES[idx]->frame_bytes);
  }
  if (idx == 0) {
    if (verbose) Serial.println("  -> unknown profile. Force one with m1 or m2.");
    return false;
  }
  prof = PROFILES[idx];
  if (verbose) Serial.printf("  -> Profile: %s (%lu B/Frame)\r\n",
      prof->name, (unsigned long)prof->frame_bytes);
  return true;
}

void prepare_input() {
  static bool ready = false;
  if (!ready) {
    setup_capture_hw();
    ready = true;
    if (signal_present()) detect_panel(true);
  }
}

} // namespace gsc
