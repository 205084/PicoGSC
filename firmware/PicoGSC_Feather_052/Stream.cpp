#include <string.h>
#include "FlmGuard.h"
#include "Stream.h"
#include "Hardware.h"
#include "Video.h"
#include "Worker.h"

namespace gsc {
static Mode mode = Mode::Stopped;
bool is_live() { return mode != Mode::Stopped; }
uint32_t frames_ok = 0, frames_to = 0, fps_shown = 0;
static uint32_t fps_count = 0, fps_last_ms = 0;
// PB180: 200 x 320 bytes per job. PB145B: 100 x 160 bytes per job.
static uint32_t half_words = 0;
static uint32_t recoveries = 0, fallback_count = 0, retry_since = 0, dma_total = 0;
static uint32_t fault_timeout = 0, fault_chain = 0, fault_fifo = 0, fault_sync = 0;
static FlmGuard guard;
static uint8_t short_failures = 0, sync_misses = 0;
static bool cooling = false, recovering = false;
static const char *last_fault = "none";
static int other_dma = -1;
static bool streaming = false;
static uint32_t stream_faults = 0, stream_frames = 0, flm_events = 0;
static bool stream_failure(const char *reason, uint32_t *counter) {
  last_fault = reason;
  if (counter) ++(*counter);
  return false;
}

static void drain_monitor() {
  if (monitor_sm < 0) return;
  while (!pio_sm_is_rx_fifo_empty(pio, monitor_sm)) {
    (void)pio_sm_get(pio, monitor_sm);
    ++flm_events;
  }
}

static void stop_stream() {
  if (!streaming) return;
  pio_sm_set_enabled(pio, sm, false);
  for (int k = 0; k<2; ++k)
    dma_channel_hw_addr(k ? other_dma : dma_ch)->al1_ctrl &= ~DMA_CH0_CTRL_TRIG_EN_BITS;
  dma_channel_abort(dma_ch);
  dma_channel_abort(other_dma);
  drain_monitor();
  stop_monitor();
  streaming = false;
  words_captured = 0; // next frame may already have overwritten the first lines
  last_complete = false;
}

static void begin_stream() {
  history_valid = false;
  half_words = prof->frame_bytes/8u;
  sync_misses = 0;
  guard.restart();
  reset_capture();
  configure_dma(dma_ch, other_dma, framebuf, half_words);
  configure_dma(other_dma, dma_ch, framebuf + half_words, half_words);
  stream_frames = flm_events = 0;
  start_monitor();
  streaming = true;
  dma_start_channel_mask(1u << dma_ch);
  pio_sm_set_enabled(pio, sm, true);
}

static bool stream_frame() {
  if (!streaming) begin_stream();
  for (int i = 0; i<2; ++i) {
    int ch = i ? other_dma : dma_ch;
    int next = i ? dma_ch : other_dma;
    uint32_t t = millis();
    while (dma_channel_is_busy(ch)) {
      drain_monitor();
      if (millis()-t > 100) return stream_failure("DMA timeout",&fault_timeout);
    }
    // Re-arm only after Core 1 releases this half.
    dma_channel_hw_addr(ch)->al1_ctrl &= ~DMA_CH0_CTRL_TRIG_EN_BITS;
    drain_monitor();
    if (pio->fdebug & (1u << (PIO_FDEBUG_RXSTALL_LSB + sm)))
      return stream_failure("RXSTALL",&fault_fifo);
    if (!dma_channel_is_busy(next)) return stream_failure("chain stopped",&fault_chain);
    if (!render_half(i)) return stream_failure("Core1 timeout", nullptr);
    dma_channel_set_write_addr(ch, framebuf + i * half_words, false);
    dma_channel_set_trans_count(ch, half_words, false);
    dma_channel_hw_addr(ch)->al1_ctrl |= DMA_CH0_CTRL_TRIG_EN_BITS;
    if (!dma_channel_is_busy(next) && !dma_channel_is_busy(ch))
      return stream_failure("late rearm",&fault_chain);
  }
  ++stream_frames;
  drain_monitor();
  if (monitor_sm >= 0 && prof->id == PANEL_PB180) {
    FlmGuard::Result result = guard.observe(flm_events, millis());
    if (result == FlmGuard::Missing) return stream_failure("FLM missing", &fault_sync);
    if (result == FlmGuard::BadCadence) return stream_failure("FLM + DMA cadence", &fault_sync);
  } else if (monitor_sm >= 0) {
    // Preserve the tested PB145B behavior.
    int32_t lead = (int32_t)(flm_events-stream_frames);
    if (lead < 0 || lead > 2) {
      if (++sync_misses >= 3) return stream_failure("FLM drift",&fault_sync);
    } else sync_misses = 0;
  }
  ++dma_total;
  return true;
}

static void clear_retry() {
  cooling = false;
  recovering = false;
  short_failures = 0;
  history_valid = false;
}

static bool capture_frame_live(uint32_t timeout_ms) {
  if (mode == Mode::Continuous && cooling && (uint32_t)(millis()-retry_since) >= DMA_RETRY_MS) {
    cooling = false;
    short_failures = 0;
    screen = SCR_NONE;
    history_valid = false;
    Serial.println("DMA retry after legacy");
  }
  while (mode == Mode::Continuous && !cooling) {
    if (stream_frame()) {
      if (recovering) { ++recoveries; recovering = false; }
      // A stream that dies every few frames must still reach backoff.
      if (stream_frames >= 30) short_failures = 0;
      return true;
    }
    stop_stream();
    history_valid = false;
    screen = SCR_NONE;
    ++stream_faults;
    recovering = true;
    Serial.printf("DMA #%lu: %s\r\n",(unsigned long)stream_faults,last_fault);
    if (pipeline_fault) return false;
    if (++short_failures >= MAX_FAILURES) {
      ++fallback_count;
      cooling = true;
      if (!forced_profile && !line_sync) detect_panel(false);
      retry_since = millis();
      Serial.printf("j0 for %u ms, then retry DMA\r\n", DMA_RETRY_MS);
    }
  }
  if (mode != Mode::Sequential) return capture_frame(timeout_ms, true);
  if (!capture_frame(timeout_ms)) return false;
  blit_frame();
  return true;
}

bool pause_stream() {
  bool active = streaming;
  if (active) {
    stop_stream();
    screen = SCR_NONE;
  }
  history_valid = false;
  return active;
}

void select_mode(Mode requested) {
  if ((requested == Mode::Pipeline || requested == Mode::Continuous) && !start_worker()) return;
  if (requested == Mode::Continuous && other_dma < 0) {
    other_dma = dma_claim_unused_channel(false);
    if (other_dma < 0) {
      Serial.println("No second DMA channel. Using j0.");
      requested = Mode::Pipeline;
    }
  }
  clear_retry();
  mode = requested;
  screen = SCR_NONE;
  switch (mode) {
    case Mode::Stopped: Serial.println("Stop"); break;
    case Mode::Sequential: Serial.println("Sequential"); break;
    case Mode::Pipeline: Serial.println("Dual-Core j0"); break;
    case Mode::Continuous: Serial.println("Dual-Core DMA"); break;
  }
}

void stream_status() {
  Serial.printf("Up %lu s | %s | DMA frames %lu | recovered %lu | fallback %lu | last %s\r\n",
    (unsigned long)(millis()/1000u),prof->name,(unsigned long)dma_total,
    (unsigned long)recoveries,(unsigned long)fallback_count,last_fault);
  Serial.printf("Timeout %lu | chain %lu | RXSTALL %lu | FLM drift %lu | legacy wait %d\r\n",
    (unsigned long)fault_timeout,(unsigned long)fault_chain,
    (unsigned long)fault_fifo,(unsigned long)fault_sync,(int)cooling);
  Serial.printf("PB180 FLM windows | extra %lu | short %lu | raw %lu | frames %lu\r\n",
    (unsigned long)guard.noisy_windows, (unsigned long)guard.short_windows,
    (unsigned long)flm_events, (unsigned long)stream_frames);
  Serial.printf("Stream requested %d | B%d | DMA errors %lu\r\n",
                mode == Mode::Continuous, video.bw_cut, (unsigned long)stream_faults);
}

static void report_frame() {
  const uint32_t now = millis();
  if (screen != SCR_LIVE) {
    if (!native_output()) {
      memset(video_buffer(), 15, 640 * 40);
      memset(video_buffer() + 640 * 440, 15, 640 * 40);
    }
    screen = SCR_LIVE;
    fps_last_ms = now;
    fps_count = 0;
    return;
  }
  ++fps_count;
  const uint32_t elapsed = now - fps_last_ms;
  if (elapsed < 1000) return;
  fps_shown = (fps_count * 1000u + elapsed / 2) / elapsed;
  fps_count = 0;
  fps_last_ms = now;
  char buf[128];
  if (streaming) {
    char label[24];
    if (prof->id == PANEL_PB145B) snprintf(label,sizeof(label),"PB145B dual");
    else snprintf(label,sizeof(label),"PB180 B%d F%u",video.bw_cut,video.bw_cut?0u:unsigned(video.filter_mode));
    snprintf(buf,sizeof(buf),"DMA %s | cap %lu/s | FLMraw %ld | frames %lu | err %lu | DVI 640x%d",
      label,(unsigned long)fps_shown,monitor_sm<0 ? -1L : (long)flm_events,
      (unsigned long)stream_frames,(unsigned long)stream_faults,native_output()?400:480);
  } else {
    snprintf(buf, sizeof(buf), "PicoGSC LIVE | %s | %.1f MB/s | cap %lu/s | DVI 640x%d",
             prof->name, last_rate / 1e6f, (unsigned long)fps_shown,native_output()?400:480);
  }
  draw_statusbar(show_status ? buf : "", C_GREEN);
  Serial.println(buf);
}

void run_bridge() {
  if (!is_live() || pipeline_fault) { delay(10); return; }
  if (screen == SCR_NOSIG) {
    if (!signal_present() || !detect_panel(false)) { delay(300); return; }
    cooling = false;
    short_failures = 0;
    screen = SCR_NONE;
  }
  if (capture_frame_live(200)) {
    history_valid = (prof->id == PANEL_PB180 && !video.bw_cut);
    frames_ok++;
    report_frame();
    return;
  }
  history_valid = false;
  frames_to++;
  if (pipeline_fault) {
    draw_statusbar("CORE1 BLIT TIMEOUT - Bridge stopped", C_RED);
    mode = Mode::Stopped;
    Serial.println("Core 1 Timeout. Please reset.");
    return;
  }
  if (line_sync) {
    set_line_sync(false);
    Serial.println("Line sync timeout, retry in standard mode");
    return;
  }
  if (!signal_present()) {
    if (screen != SCR_NOSIG) draw_nosignal();
    delay(300);
  } else {
    if (detect_panel(false)) screen = SCR_NONE;
    else draw_statusbar("SYNC PRESENT, CAPTURE EMPTY - e / a", C_YELLOW);
    delay(50);
  }
}

} // namespace gsc
