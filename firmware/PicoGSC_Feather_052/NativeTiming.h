#pragma once
// Only included in Video.cpp after the HSTX driver. The public resolution
// enum has no 640x400. This optional adapter depends on Adafruit's private
// field names. No struct layout assumptions, pointer offsets or clock changes.
#if PICOGSC_NATIVE_TIMING
#include <hardware/sync.h>
namespace gsc { namespace timing {
using Driver = pimoroni::DVHSTX;
template<class Tag, typename Tag::Ptr member> struct Access {
  friend typename Tag::Ptr field(Tag) { return member; }
};
struct Device { using Ptr=Driver DVHSTX8::*; friend Ptr field(Device); };
struct Scan { using Ptr=volatile int Driver::*; friend Ptr field(Scan); };
struct Lines { using Ptr=int Driver::*; friend Ptr field(Lines); };
struct Blank { using Ptr=int Driver::*; friend Ptr field(Blank); };
template struct Access<Device,&DVHSTX8::hstx>;
template struct Access<Scan,&Driver::v_scanline>;
template struct Access<Lines,&Driver::v_total_active_lines>;
template struct Access<Blank,&Driver::v_inactive_total>;

// Call on the core owning the DVI IRQ, with capture paused. Both modes
// keep the same horizontal timing and allocation. Switch in vertical blank
// so the IRQ's equality test cannot skip the new end of frame.
inline bool apply(DVHSTX8 &out, bool native) {
  Driver &driver=out.*field(Device{});
  volatile int &line=driver.*field(Scan{});
  volatile int &total=driver.*field(Lines{});
  volatile int &blank=driver.*field(Blank{});
  if (total-blank != 480 && total-blank != 400) return false;
  static const int original_blank=blank;
  static const int original_total=total;
  const uint32_t start=millis();
  while (millis()-start<80) {
    if (line>=24) continue;
    uint32_t irq=save_and_disable_interrupts();
    if (line<24) {
      blank=native ? 49 : original_blank;
      total=native ? 449 : original_total;
      restore_interrupts(irq);
      return true;
    }
    restore_interrupts(irq);
  }
  return false;
}
} }
#endif
