#include "Hardware.h"
#include "Worker.h"
#include <hardware/gpio.h>
#include <hardware/structs/sio.h>
#include <hardware/timer.h>

namespace gsc {
PIO pio = pio0;
int dma_ch = -1, monitor_sm = -1;
uint32_t framebuf[BUF_WORDS];
uint32_t words_captured = 0;
bool last_complete = false, last_overrun = false;
bool edge_fall = true, line_sync = false;
static uint prog_offset = 0;

// The standard WAIT PIN instructions address GPIOs relative to IN_BASE.
static_assert(PIN_DATA_BASE == 22 && PIN_CL2 == 4 && PIN_CL1 == 5 && PIN_FLM == 6,
              "Update the PIO wait offsets when changing pins");
static const uint16_t prog_fall_instr[] = {
  0x2030, 0x20b0, 0x202f, 0x20af,
  0x20ae, 0x202e, 0x4008
};
static const uint16_t prog_rise_instr[] = {
  0x2030, 0x20b0, 0x202f, 0x20af,
  0x202e, 0x20ae, 0x4008
};
static const struct pio_program prog_fall = { .instructions = prog_fall_instr, .length = 7, .origin = -1 };
static const struct pio_program prog_rise = { .instructions = prog_rise_instr, .length = 7, .origin = -1 };
// Optional PB180 diagnostic: 10 groups of 32 bytes per CL1 pulse.
// JMP targets are relative to the program and relocated by pio_add_program.
static const uint16_t line_code[] = {
  static_cast<uint16_t>(pio_encode_wait_gpio(false, PIN_FLM)),
  static_cast<uint16_t>(pio_encode_wait_gpio(true, PIN_FLM)),
  static_cast<uint16_t>(pio_encode_wait_gpio(false, PIN_CL1)),
  static_cast<uint16_t>(pio_encode_wait_gpio(true, PIN_CL1)),
  static_cast<uint16_t>(pio_encode_set(pio_x, 9)),
  static_cast<uint16_t>(pio_encode_set(pio_y, 31)),
  static_cast<uint16_t>(pio_encode_wait_gpio(true, PIN_CL2)),
  static_cast<uint16_t>(pio_encode_wait_gpio(false, PIN_CL2)),
  static_cast<uint16_t>(pio_encode_in(pio_pins, 8)),
  static_cast<uint16_t>(pio_encode_jmp_y_dec(6)),
  static_cast<uint16_t>(pio_encode_jmp_x_dec(5))
};
static const struct pio_program line_prog = {
  .instructions = line_code, .length = 11, .origin = -1
};
static const struct pio_program *active_capture_program() {
  if (line_sync) return &line_prog;
  return edge_fall ? &prog_fall : &prog_rise;
}

static void load_program() {
  const struct pio_program *p = active_capture_program();
  prog_offset = pio_add_program(pio, p);
  pio_sm_config c = pio_get_default_sm_config();
  sm_config_set_in_pins(&c, PIN_DATA_BASE);
  sm_config_set_in_shift(&c, true, true, 32);
  sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
  sm_config_set_clkdiv(&c, 1.0f);
  sm_config_set_wrap(&c, prog_offset + (line_sync ? 2 : 4), prog_offset + p->length - 1);
  pio_sm_init(pio, sm, prog_offset, &c);
}

static void unload_program() {
  pio_sm_set_enabled(pio, sm, false);
  pio_remove_program(pio, active_capture_program(), prog_offset);
}

void set_line_sync(bool enabled) {
  unload_program();
  line_sync = enabled;
  edge_fall = true;
  load_program();
  Serial.printf("PB180 Sync %s | FALL\r\n", enabled ? "CL1 per row" : "Standard");
}

void toggle_edge() {
  if (line_sync) { Serial.println("Select x0 first"); return; }
  unload_program();
  edge_fall = !edge_fall;
  load_program();
  Serial.println(edge_fall ? "FALL" : "RISE");
}

void setup_capture_hw() {
  for (uint p = PIN_DATA_BASE; p < PIN_DATA_BASE + 8; p++) {
    gpio_init(p); gpio_set_dir(p, GPIO_IN); gpio_disable_pulls(p);
  }
  for (uint p = PIN_CL2; p <= PIN_FLM; p++) {
    gpio_init(p); gpio_set_dir(p, GPIO_IN); gpio_disable_pulls(p);
  }
  gpio_init(PIN_BLANK); gpio_set_dir(PIN_BLANK, GPIO_IN); gpio_disable_pulls(PIN_BLANK);
  gpio_init(PIN_MF);    gpio_set_dir(PIN_MF,    GPIO_IN); gpio_disable_pulls(PIN_MF);
  pio_sm_claim(pio, sm);
  load_program();
  dma_ch = dma_claim_unused_channel(true);
}

void reset_capture() {
  words_captured = 0;
  last_complete = last_overrun = false;
  pio_sm_set_enabled(pio, sm, false);
  pio_sm_clear_fifos(pio, sm);
  pio_sm_restart(pio, sm);
  pio_sm_clkdiv_restart(pio, sm);
  pio_sm_exec(pio, sm, pio_encode_jmp(prog_offset));
  pio->fdebug = 1u << (PIO_FDEBUG_RXSTALL_LSB + sm);
}

void configure_dma(int ch, int next, uint32_t *dest, uint32_t words) {
  dma_channel_config dc = dma_channel_get_default_config(ch);
  channel_config_set_transfer_data_size(&dc, DMA_SIZE_32);
  channel_config_set_read_increment(&dc, false);
  channel_config_set_write_increment(&dc, true);
  channel_config_set_dreq(&dc, pio_get_dreq(pio, sm, false));
  channel_config_set_chain_to(&dc, next);
  dma_channel_configure(ch, &dc, dest, &pio->rxf[sm], words, false);
}

static void start_single(uint32_t words, bool parallel) {
  reset_capture();
  configure_dma(dma_ch, dma_ch, framebuf, words);
  if (parallel) start_lines(dma_ch);
  dma_start_channel_mask(1u << dma_ch);
  pio_sm_set_enabled(pio, sm, true);
}

bool capture_frame(uint32_t timeout_ms, bool parallel) {
  const uint32_t words = prof->frame_bytes / 4;
  start_single(words, parallel);
  uint32_t start = millis();
  while (dma_channel_is_busy(dma_ch)) {
    if (millis() - start > timeout_ms) {
      words_captured = words - dma_channel_hw_addr(dma_ch)->transfer_count;
      dma_channel_abort(dma_ch);
      pio_sm_set_enabled(pio, sm, false);
      if (parallel) finish_lines(true);
      return false;
    }
    tight_loop_contents();
  }
  pio_sm_set_enabled(pio, sm, false);
  last_overrun = pio->fdebug & (1u << (PIO_FDEBUG_RXSTALL_LSB + sm));
  words_captured = words;
  last_complete = true;
  return !parallel || finish_lines(false);
}

// GPIO polling misses short pulses. Use DMA throughput for panel selection.
float edge_hz(uint pin, uint win_ms) {
  const uint32_t mask = 1u << pin;
  const uint32_t win_us = win_ms * 1000u;
  uint32_t t0 = time_us_32(), dt = 0, guard = 0, edges = 0;
  uint32_t prev = sio_hw->gpio_in & mask;
  while (1) {
    uint32_t now = sio_hw->gpio_in & mask;
    if (now != prev) { edges++; prev = now; }
    if ((++guard & 0xFF) == 0) { dt = time_us_32() - t0; if (dt > win_us) break; }
  }
  if (!dt) return 0.0f;
  return (edges / 2.0f) * (1000000.0f / dt);
}

float measure_byte_rate() {
  start_single(BUF_WORDS, false);
  uint32_t t_start = millis();
  while (dma_channel_hw_addr(dma_ch)->transfer_count > BUF_WORDS - 256) {
    if (millis() - t_start > 400) {
      dma_channel_abort(dma_ch); pio_sm_set_enabled(pio, sm, false);
      return -1.0f;
    }
  }
  uint32_t n0 = dma_channel_hw_addr(dma_ch)->transfer_count;
  uint32_t t0 = time_us_32();
  uint32_t n1 = n0, dt = 0;
  while (1) {
    n1 = dma_channel_hw_addr(dma_ch)->transfer_count;
    dt = time_us_32() - t0;
    if (n0 - n1 >= 4000 || dt > 60000 || !dma_channel_is_busy(dma_ch)) break;
  }
  dma_channel_abort(dma_ch);
  pio_sm_set_enabled(pio, sm, false);
  if (!dt || n1 >= n0) return -1.0f;
  return (float)((n0 - n1) * 4u) * (1000000.0f / (float)dt);
}

// Both the live watchdog and the serial FLM test use this state machine.
static uint monitor_offset;
static const uint16_t monitor_code[] = {
  (uint16_t)pio_encode_wait_gpio(false, PIN_FLM),
  (uint16_t)pio_encode_wait_gpio(true, PIN_FLM),
  (uint16_t)pio_encode_push(false, false)
};
static const struct pio_program monitor_program = {
  .instructions = monitor_code, .length = 3, .origin = -1
};

void start_monitor() {
  if (pio_can_add_program(pio, &monitor_program))
    monitor_sm = pio_claim_unused_sm(pio, false);
  if (monitor_sm >= 0) {
    monitor_offset = pio_add_program(pio, &monitor_program);
    pio_sm_config cfg = pio_get_default_sm_config();
    sm_config_set_wrap(&cfg, monitor_offset, monitor_offset+2);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio, monitor_sm, monitor_offset, &cfg);
    pio_sm_clear_fifos(pio, monitor_sm);
    pio_sm_set_enabled(pio, monitor_sm, true);
  }
}

void stop_monitor() {
  if (monitor_sm >= 0) {
    pio_sm_set_enabled(pio, monitor_sm, false);
    pio_sm_unclaim(pio, monitor_sm);
    pio_remove_program(pio, &monitor_program, monitor_offset);
    monitor_sm = -1;
  }
}

void measure_flm_direct() {
  start_monitor();
  int id = monitor_sm;
  if (id < 0) { Serial.println("FLM monitor unavailable"); return; }
  uint32_t first = 0, prev = 0, shortest = 0xffffffffu, longest = 0;
  unsigned count = 0;
  uint32_t start = millis();
  while (count < 17 && millis() - start < 800) {
    if (pio_sm_is_rx_fifo_empty(pio, id)) continue;
    (void)pio_sm_get(pio, id);
    uint32_t now = time_us_32();
    if (count == 0) first = now;
    else {
      uint32_t period = now - prev;
      if (period < shortest) shortest = period;
      if (period > longest) longest = period;
    }
    prev = now;
    ++count;
  }
  stop_monitor();
  if (count == 17 && prev != first)
    Serial.printf("FLM direct %.3f Hz | min %lu max %lu us (16 periods)\r\n",
                  16000000.0 / (prev - first), (unsigned long)shortest, (unsigned long)longest);
  else Serial.printf("FLM Timeout: %u edges\r\n", count);
}

} // namespace gsc
