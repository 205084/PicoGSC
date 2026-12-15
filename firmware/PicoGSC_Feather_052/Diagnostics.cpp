#include "Console.h"
#include "Capture.h"
#include "Stream.h"
#include "Worker.h"
#include "Video.h"
#include <hardware/gpio.h>
#include <hardware/timer.h>

namespace gsc {
static uint32_t frame_hash() {
  uint32_t h = 2166136261u;
  const uint8_t *b = (const uint8_t *)framebuf;
  for (uint32_t i = 0; i < prof->frame_bytes; i++) { h ^= b[i]; h *= 16777619u; }
  return h;
}

void print_status_line() {
  Serial.printf("Profile %s | Bytes: %lu/%lu | %s | Overrun: %s\r\n",
    prof->name, (unsigned long)(words_captured * 4),
    (unsigned long)prof->frame_bytes,
    last_complete ? "COMPLETE" : "TIMEOUT",
    last_overrun ? "YES (possible artifact)" : "no");
}

static void cmd_verify() {
  Serial.println("Verify: 2x Capture, hash comparison (static image)...");
  if (!capture_frame(500)) { Serial.println("Frame 1: TIMEOUT."); return; }
  uint32_t c1 = frame_hash();
  if (!capture_frame(500)) { Serial.println("Frame 2: TIMEOUT."); return; }
  uint32_t c2 = frame_hash();
  if (c1 == c2) Serial.printf("Matching hashes (%08lX).\r\n", (unsigned long)c1);
  else Serial.printf("Different hashes: %08lX vs %08lX\r\n",
                     (unsigned long)c1, (unsigned long)c2);
}

void cmd_stats() {
  print_status_line();
  if (!words_captured) return;
  const uint8_t *b = (const uint8_t *)framebuf;
  uint32_t n = words_captured * 4;
  if (prof->bpp == 1) {
    uint32_t ones = 0;
    for (uint32_t i = 0; i < n; i++) ones += __builtin_popcount(b[i]);
    Serial.printf("Set bits: %lu of %lu (%.1f%%)\r\n",
      (unsigned long)ones, (unsigned long)(n * 8), 100.0f * ones / (n * 8));
  } else {
    for (int bit = 0; bit<8; ++bit) {
      uint32_t ones = 0;
      for (uint32_t i = 0; i<n; ++i) ones += (b[i]>>bit)&1;
      Serial.printf("D%d GP%u HIGH %lu/%lu\r\n",bit,PIN_DATA_BASE+bit,
                    (unsigned long)ones,(unsigned long)n);
    }
    uint32_t hist[16] = {0};
    for (uint32_t i = 0; i < n; i++) { hist[b[i] & 0xF]++; hist[b[i] >> 4]++; }
    Serial.println("Nibble histogram:");
    for (int v = 0; v < 16; v++) Serial.printf("  %2d : %lu\r\n", v, (unsigned long)hist[v]);
  }
  Serial.printf("Bridge: %lu Frames ok, %lu Timeouts, Pipeline %lu Frames/s\r\n",
    (unsigned long)frames_ok, (unsigned long)frames_to, (unsigned long)fps_shown);
}

static void hexdump_range(uint32_t start, uint32_t len) {
  const uint8_t *b = (const uint8_t *)framebuf;
  uint32_t n = words_captured * 4;
  for (uint32_t off = start; off < start + len && off < n; off += 16) {
    Serial.printf("%06lX: ", (unsigned long)off);
    for (int i = 0; i < 16 && off + i < n; i++) Serial.printf("%02X ", b[off + i]);
    Serial.println();
  }
}

static void cmd_pgm() {
  if (words_captured * 4 < prof->frame_bytes) { Serial.println("No complete frame."); return; }
  const uint8_t *b = (const uint8_t *)framebuf;
  Serial.println("### PGM BEGIN ###");
  Serial.println("P2");
  Serial.printf("# PicoGSC raw frame, Profile %s, Edge %s\r\n", prof->name, edge_fall ? "FALL" : "RISE");
  Serial.println("640 400");
  Serial.println(prof->bpp == 1 ? "1" : "15");
  int col = 0;
  if (prof->bpp == 1) {
    // Dual scan stores both display halves in each input byte.
    for (int half = 0; half < 2; half++)
      for (int y = 0; y < 200; y++) {
        int off = half ? (video.frame_offset + video.lower_offset) : video.frame_offset;
        int ys = (((y - off) % 200) + 200) % 200;
        const uint8_t *s = b + (uint32_t)ys * 160;
        for (int x = 0; x < 160; x++) {
          uint8_t by = s[x];
          uint8_t nib = ((half == 0) != video.half_swap) ? (by >> 4) : (by & 0x0F);
          for (int i = 0; i < 4; i++) {
            int k = video.bit_msb_left ? (3 - i) : i;
            Serial.printf("%d ", (nib >> k) & 1);
            if (++col >= 32) { Serial.println(); col = 0; }
          }
        }
      }
  } else {
    for (uint32_t i = 0; i < prof->frame_bytes; i++) {
      uint8_t by = b[i];
      uint8_t p1 = video.nib_hi_first ? (by >> 4) : (by & 0xF);
      uint8_t p2 = video.nib_hi_first ? (by & 0xF) : (by >> 4);
      Serial.printf("%d %d ", p1, p2);
      if (++col >= 16) { Serial.println(); col = 0; }
    }
  }
  if (col) Serial.println();
  Serial.println("### PGM END ###");
}

static void cmd_bench() {
  if (!capture_frame(500)) { Serial.println("Bench: Capture-Timeout."); return; }
  uint32_t t_blit;
  if (!benchmark_worker(t_blit)) { Serial.println("Core 1 Timeout. Reset required."); return; }
  uint32_t t1 = time_us_32();
  bool ok = capture_frame(500);
  uint32_t t_cap = time_us_32() - t1;
  last_rate = measure_byte_rate();
  float frame_hz = (last_rate > 0.0f) ? last_rate / (float)prof->frame_bytes : 0.0f;

  Serial.printf("Bench %s:\r\n", prof->name);
  Serial.printf("  Blit Core1 %6lu us\r\n", (unsigned long)t_blit);
  Serial.printf("  Capture    %6lu us (including FLM wait)%s\r\n",
    (unsigned long)t_cap, ok ? "" : " TIMEOUT");
  if (frame_hz > 1.0f) {
    float frame_us = 1000000.0f / frame_hz;
    Serial.printf("  Data rate %.2f MB/s -> input %.1f Hz, frame duration %.0f us\r\n",
      last_rate / 1e6f, frame_hz, frame_us);
    Serial.printf("  Core 1 uses %.0f%% of a frame\r\n",
      100.0f * t_blit / frame_us);
  } else {
    Serial.println("  No measurable data rate. Check the source.");
  }
  Serial.printf("  Last measured: %lu fps\r\n", (unsigned long)fps_shown);
}

static void cmd_inputs() {
  uint32_t hm = 0, hb = 0; const uint32_t N = 10000;
  for (uint32_t i = 0; i < N; i++) {
    if (gpio_get(PIN_MF)) hm++;
    if (gpio_get(PIN_BLANK)) hb++;
    delayMicroseconds(10);
  }
  Serial.printf("M_F: %.1f%% high, %.1f Hz | DISP_BLANK: %.1f%% high\r\n",
    100.0f * hm / N, edge_hz(PIN_MF, 300), 100.0f * hb / N);
  Serial.printf("Last data rate: %.2f MB/s | Profile %s\r\n",
    last_rate / 1e6f, prof->name);
  Serial.printf("FLM %.1f Hz / CL1 %.0f Hz -- Polling can miss narrow pulses\r\n",
    edge_hz(PIN_FLM, 200), edge_hz(PIN_CL1, 100));
  Serial.println("  (DVI interrupts may affect polling. Use y for FLM.)");
}

static void print_heap() {
  int available = rp2040.getFreeHeap();
  int used = rp2040.getUsedHeap();
  int total = rp2040.getTotalHeap();
  Serial.printf("Heap bytes: free %d | used %d | total %d\r\n",available,used,total);
  Serial.printf("Capture static %lu B | DVI pixels %lu B | filter LUT %lu B\r\n",
    (unsigned long)sizeof(framebuf),(unsigned long)(OUT_W*OUT_H),
    (unsigned long)filter_bytes());
}
// DVI keeps the unfiltered reference. No second capture buffer required.
// Single shots can skip source frames. Counts are observations, not errors.
static void gray_probe() {
  if (prof->id != PANEL_PB180 || video.bw_cut) {
    Serial.println("V requires PB180 and B0"); return;
  }
  history_valid = false;
  screen = SCR_NONE;
  if (!capture_frame(500)) { Serial.println("V reference timeout"); return; }
  blit_frame();
  unsigned stalls = last_overrun;
  uint32_t delta[16] = {};
  for (int i = 0;i<8;++i) {
    if (!capture_frame(500)) { Serial.println("V capture timeout"); return; }
    stalls+=last_overrun;
    compare_reference(delta);
  }
  Serial.printf("V 8 samples vs reference: equal %lu | +/-1 %lu | +/-2 %lu | >=3 %lu | RXSTALL %u/9\r\n",
    (unsigned long)delta[0],(unsigned long)delta[1],(unsigned long)delta[2],
    2048000UL-delta[0]-delta[1]-delta[2],stalls);
}

bool diagnostic(char cmd, int arg) {
  switch (cmd) {
    case 'R': print_heap(); return true;
    case 's': cmd_stats(); return true;
    case 'c': capture_frame(500); print_status_line(); return true;
    case 'i': cmd_inputs(); return true;
    case 'y': measure_flm_direct(); return true;
  }
  if (!EXTRA_DIAGNOSTICS) return false;
  switch (cmd) {
    case 'z': if (start_worker()) cmd_bench(); break;
    case 'v': cmd_verify(); break;
    case 'V': gray_probe(); break;
    case 'p': cmd_pgm(); break;
    case 'd': hexdump_range(0, 512); break;
    case 'D': hexdump_range(0, words_captured * 4); break;
    case 'l':
      if (arg >= 0 && arg < prof->lines_per_frame)
        hexdump_range(arg * prof->line_bytes, prof->line_bytes);
      break;
    default: return false;
  }
  return true;
}

} // namespace gsc
