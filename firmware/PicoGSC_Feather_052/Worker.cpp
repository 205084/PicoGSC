#include <atomic>
#include "Worker.h"
#include "Video.h"
#include "Profiles.h"
#include <pico/platform.h>
#include <hardware/dma.h>
#include <hardware/timer.h>

namespace gsc {
// Only one job may own framebuf at a time. Core 0 publishes the job after
// DMA setup and waits for Idle before reusing data or changing the profile.
enum class Job : uint32_t { Idle, First, Second, Lines, Bench };
static std::atomic<Job> job{Job::Idle};
static std::atomic<bool> worker_ready{false}, cancel_lines{false};
static int line_channel;
static uint32_t bench_us;
bool pipeline_fault = false;

static void submit(Job next) {
  job.store(next, std::memory_order_release);
  __dmb();
  __sev();
}

static bool wait_idle(uint32_t timeout) {
  uint32_t start = millis();
  while (job.load(std::memory_order_acquire) != Job::Idle) {
    if (millis() - start > timeout) {
      pipeline_fault = true;
      return false;
    }
    tight_loop_contents();
  }
  return true;
}

// The fallback pipeline follows DMA at line granularity, including on j0.
static void follow_lines() {
  const uint32_t words = prof->frame_bytes / 4;
  const uint32_t stride = prof->line_bytes / 4;
  for (int y = 0; y < prof->lines_per_frame; ++y) {
    const uint32_t threshold = words - (y + 1) * stride;
    while (dma_channel_hw_addr(line_channel)->transfer_count > threshold) {
      if (cancel_lines.load(std::memory_order_relaxed)) return;
      tight_loop_contents();
    }
    if (cancel_lines.load(std::memory_order_relaxed)) return;
    __dmb();
    render_rows(y, y + 1);
  }
}

static void worker_entry() {
  worker_ready.store(true);
  for (;;) {
    Job next = job.load(std::memory_order_acquire);
    if (next == Job::Idle) { __wfe(); continue; }
    if (next == Job::Lines) {
      follow_lines();
    } else if (next == Job::Bench) {
      uint32_t start = time_us_32();
      for (int i = 0; i < 4; ++i) blit_frame();
      bench_us = (time_us_32() - start) / 4;
    } else {
      int count = prof->lines_per_frame / 2;
      int first = next == Job::First ? 0 : count;
      render_rows(first, first + count);
    }
    job.store(Job::Idle, std::memory_order_release);
  }
}

bool worker_running() { return worker_ready.load(); }

bool start_worker() {
  uint32_t start = millis();
  while (!worker_ready && millis() - start < 500) tight_loop_contents();
  Serial.println(worker_ready ? "Core 1 ready" : "Core 1 Timeout");
  return worker_ready;
}

bool render_half(unsigned half) {
  submit(half ? Job::Second : Job::First);
  return wait_idle(50);
}

void start_lines(int channel) {
  line_channel = channel;
  cancel_lines.store(false);
  submit(Job::Lines);
}

bool finish_lines(bool cancel) {
  if (cancel) cancel_lines.store(true);
  return wait_idle(cancel ? 50 : 100);
}

bool benchmark_worker(uint32_t &micros_per_frame) {
  submit(Job::Bench);
  if (!wait_idle(1000)) return false;
  micros_per_frame = bench_us;
  return true;
}

} // namespace gsc

// Use the core's FIFO interrupt handler for its EEPROM flash lockout.
bool core1_separate_stack = true;
void loop1() { gsc::worker_entry(); }
