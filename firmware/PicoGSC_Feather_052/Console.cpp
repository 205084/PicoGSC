#include "Console.h"
#include "Settings.h"
#include "Capture.h"
#include "Stream.h"
#include "Video.h"
#include "Menu.h"
#include "Worker.h"
#include <hardware/clocks.h>
#include <stdlib.h>
#include <string.h>

namespace gsc {
static void help() {
  Serial.println("K-50..50 Contrast | S Save settings");
  Serial.println("N No Signal preview | j Resume");
  Serial.println("M Menu/OK | + up | - down | X back");
  Serial.println("j DMA | j0 Pipeline | g Stop/Sequential | t Test | f Still | q Status");
  Serial.println("C0..11 color | F0 off F1/F2 threshold F3 average | B0..15");
  Serial.println("m0 Auto m1 PB180 m2 PB145B | a Detect | x0/x1 Sync | e Edge");
  Serial.println("n Nibble | u Halves | b Bits | k Polarity | r<n> image offset | o<n> lower offset");
  Serial.println("R Heap | w Core 1 | c Capture | i Levels | y FLM | s Stats | h Help");
  if (EXTRA_DIAGNOSTICS)
    Serial.println("v Hash | V Gray | z Benchmark | d/D Hex | l<n> Row | p PGM");
}

static void status() {
  Serial.printf("PicoGSC %s | SYS %lu Hz | Core1 %u | live %u | %s | C%u F%u\r\n",
    FW_VERSION, (unsigned long)clock_get_hz(clk_sys), unsigned(worker_running()),
    unsigned(is_live()), edge_fall ? "FALL" : "RISE", unsigned(video.tint), unsigned(video.filter_mode));
  Serial.printf("n %d u %d b %d k %d r%d o%d\r\n",
    video.nib_hi_first, video.half_swap, video.bit_msb_left, video.mono_invert, video.frame_offset, video.lower_offset);
  Serial.printf("Color %s | Contrast %+d | DVI 640x%d\r\n",tone_name(),video.contrast,native_output()?400:480);
  stream_status();
}

static bool change_video(char cmd, int arg, bool has_arg) {
  switch (cmd) {
    case 'K':
      if (!has_arg || arg < -50 || arg > 50) return false;
      video.contrast=arg;
      break;
    case 'C':
      if (arg < 0 || arg >= TONE_COUNT) return false;
      video.tint = arg;
      break;
    case 'F':
      if (arg < 0 || arg > 3) return false;
      video.filter_mode = arg;
      break;
    case 'B':
      if (arg<0 || arg>15 || prof->id != PANEL_PB180) return false;
      video.bw_cut = arg;
      break;
    case 'u': video.half_swap = !video.half_swap; break;
    case 'b': video.bit_msb_left = !video.bit_msb_left; break;
    case 'k': video.mono_invert = !video.mono_invert; break;
    case 'n': video.nib_hi_first = !video.nib_hi_first; break;
    case 'o': video.lower_offset = has_arg ? (arg%200 + 200)%200 : !video.lower_offset; break;
    case 'r': video.frame_offset = has_arg ? (arg%400 + 400)%400 : (video.frame_offset+1)%400; break;
    default: return false;
  }
  update_video();
  return true;
}

static void execute(const char *line) {
  const char cmd = line[0];
  if (!line[1] && menu_command(cmd)) return;
  if (menu_open()) dismiss_menu();
  const bool has_arg = line[1] != 0;
  char *end = nullptr;
  long value = has_arg ? strtol(line+1, &end, 10) : -1;
  if (has_arg && (*end || value < -32768 || value > 32767)) { help(); return; }
  int arg = int(value);
  bool was_streaming = pause_stream();
  if (!strchr("CFRthwqNKS", cmd)) prepare_input();
  if (was_streaming && strchr("sdDlp", cmd)) capture_frame(500);
  switch (cmd) {
    case 'S':
      if (has_arg) help();
      else Serial.println(save_settings()? "Settings saved" : "Save failed");
      break;
    case 'j': select_mode(arg == 0 ? Mode::Pipeline : Mode::Continuous); break;
    case 'g': select_mode(is_live() ? Mode::Stopped : Mode::Sequential); break;
    case 'w': start_worker(); status(); break;
    case 'q': status(); break;
    case 'N': select_mode(Mode::Stopped); draw_nosignal(); break;
    case 't': select_mode(Mode::Stopped); draw_testpattern(); break;
    case 'f':
      select_mode(Mode::Stopped);
      if (capture_frame(500)) { draw_snapshot(); cmd_stats(); }
      else print_status_line();
      break;
    case 'a': detect_panel(true); screen = SCR_NONE; break;
    case 'm':
      if (arg>2 || arg<0) { help(); break; }
      forced_profile = arg;
      detect_panel(true);
      if (forced_profile) Serial.println(prof->name);
      screen = SCR_NONE;
      break;
    case 'x':
      if (arg == 1 && prof->id != PANEL_PB180) Serial.println("x1 requires PB180");
      else set_line_sync(arg == 1);
      break;
    case 'e': toggle_edge(); break;
    case 'h': help(); break;
    default:
      if (change_video(cmd,arg,has_arg)) status();
      else if (!diagnostic(cmd,arg)) help();
  }
}

void read_commands() {
  static char line[32];
  static unsigned pos = 0;
  static bool overflow = false;
  while (!pipeline_fault && Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      line[pos] = 0;
      if (overflow) Serial.println("Command too long");
      else if (pos) execute(line);
      pos = 0;
      overflow = false;
    } else if (pos<sizeof(line)-1) line[pos++] = ch;
    else overflow = true;
  }
}

} // namespace gsc
