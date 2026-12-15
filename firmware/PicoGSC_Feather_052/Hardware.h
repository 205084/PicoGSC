#pragma once
#include "Capture.h"
#include <hardware/pio.h>
#include <hardware/dma.h>

namespace gsc {
// Shared exclusively by Capture.cpp and Stream.cpp.
extern PIO pio;
constexpr uint sm = 0;
extern int dma_ch, monitor_sm;
void reset_capture();
void configure_dma(int ch, int next, uint32_t *dest, uint32_t words);
void start_monitor();
void stop_monitor();

} // namespace gsc
