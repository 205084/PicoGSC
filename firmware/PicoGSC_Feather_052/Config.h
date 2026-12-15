#pragma once
#include <Arduino.h>

namespace gsc {
constexpr char FW_VERSION[] = "0.5.2";
constexpr unsigned OUT_W = 640, OUT_H = 480;
#define PICOGSC_NATIVE_TIMING 1  // Set to 0 for drivers without the vertical timing fields.
constexpr unsigned PIN_DATA_BASE = 22, PIN_CL2 = 4, PIN_CL1 = 5, PIN_FLM = 6;
constexpr unsigned PIN_BLANK = 9, PIN_MF = 0;
constexpr unsigned KEY_MENU = 20, KEY_PLUS = 1, KEY_MINUS = 10;
constexpr unsigned DEBOUNCE_MS = 25, HOLD_MS = 650;
constexpr bool USE_MINUS_KEY = true; // GP10 requires an isolated CEC connection.
constexpr unsigned DMA_RETRY_MS = 5000, MAX_FAILURES = 3;
constexpr unsigned DEFAULT_FILTER = 3, DEFAULT_TINT = 0;
constexpr bool EXTRA_DIAGNOSTICS = true; // dumps, PGM, benchmark and pixel comparison

} // namespace gsc
