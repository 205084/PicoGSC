#pragma once
#include <stdint.h>

namespace gsc {
// PB180: the monitor counts raw FLM edges independently of the capture SM.
// Additional edges alone cannot show whether a DMA frame was lost.
struct FlmGuard {
  enum Result { Ok, Missing, BadCadence };
  uint32_t previous = 0, window_start = 0, start_ms = 0;
  uint32_t noisy_windows = 0, short_windows = 0;
  uint8_t frames = 0, silent = 0, short_run = 0;

  void restart() {
    previous = window_start = start_ms = 0;
    frames = silent = short_run = 0;
  }

  Result observe(uint32_t raw, uint32_t now) {
    if (raw == previous) {
      if (++silent >= 3) return Missing;
    } else silent = 0;
    previous = raw;

    // Exclude the initial wait for FLM and allow one edge at a boundary.
    if (!frames) {
      window_start = raw;
      start_ms = now;
      frames = 1;
      return Ok;
    }
    if (++frames <= 8) return Ok;
    const uint32_t edges = raw - window_start;
    const uint32_t elapsed = now - start_ms;
    frames = 1;
    window_start = raw;
    start_ms = now;
    if (edges < 7) {
      ++short_windows;
      if (++short_run >= 2) return Missing;
    } else short_run = 0;
    if (edges > 9) {
      ++noisy_windows;
      // 8 frames in 64..160 ms covers 50..125 fps, including boot.
      if (elapsed < 64 || elapsed > 160) return BadCadence;
    }
    return Ok;
  }
};
} // namespace gsc
