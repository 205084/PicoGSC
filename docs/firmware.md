# How PicoGSC 0.5.2 turns panel data into pixels

[Quick start](../README.md) · [Firmware sources](../firmware/PicoGSC_Feather_052) · [Bench measurements](../gsc-bus.md)

## Detecting the bus format

[Profiles.cpp](../firmware/PicoGSC_Feather_052/Profiles.cpp) measures the incoming byte rate. Above 5 MB/s it chooses PB180. Above 0.8 MB/s through 5 MB/s it chooses PB145B. Lower rates return unknown. These are prototype thresholds. The reported M_F frequency is a diagnostic. A static M_F was normal on the tested 180.

| Profile | How one byte maps to the LCD | Frame |
|---|---|---|
| PB180 | Two horizontal pixels, high nibble first by default. Code 0 is white and 15 is black. | 320 bytes × 400 lines |
| PB145B | Four bits for each half of a dual-scan panel. One 160-byte transfer supplies the upper row and the corresponding row 200 lines below it. | 160 bytes × 200 paired rows |

The Mac can change its desktop depth while the PB180 still sends two four-bit codes per byte. In one black-and-white capture all 256,000 pixels were either 0 or 15. In another capture we saw 0, 4, 8 and 14. A histogram describes that screen. The firmware does not infer a unique Mac model or desktop depth from it.

Use `a` for detection, `m1` or `m2` to force a profile and `m0` to return to automatic selection. Different machines may require different harnesses.

## Where the frame time went

At 69.94 Hz the 180 supplies a frame every 14.30 ms. A measured standalone Core 1 conversion took about 4 ms. Waiting for the next first-line marker (FLM) after finishing a whole frame could cost another frame period. The intermediate pipeline often captured only about 35 frames/s.

1. [Capture.cpp](../firmware/PicoGSC_Feather_052/Capture.cpp) synchronizes a PIO state machine to FLM and CL1, then samples eight data lines on CL2. The default sampling edge is falling.
2. [Stream.cpp](../firmware/PicoGSC_Feather_052/Stream.cpp) chains two DMA channels. On the PB180 each fills a 64,000-byte half while the other half is available for conversion.
3. [Worker.cpp](../firmware/PicoGSC_Feather_052/Worker.cpp) renders the completed half on Core 1. Core 0 waits for its release before rearming that channel. The other DMA channel continues transferring data.
4. HSTX scans out the indexed framebuffer independently. The 70 captures/s at 128,000 bytes each amount to 8.96 MB/s of input. A 60 Hz monitor cannot show every one of those frames.

## Why F3 looks different

Fine textures in the Monitors control panel exposed a flicker that large gray areas mostly hid. The `V` diagnostic takes a reference and compares eight further samples at the same pixel coordinates. Here is one static-screen run from development.

| Absolute code change | Pixel comparisons |
|---|---:|
| 0 | 1,773,952 |
| 1 | 0 |
| 2 | 274,048 |
| 3 or more | 0 |

About 13.4% of comparisons differed by exactly two codes. The captures can skip input frames and one of the nine captures flagged RXSTALL. This is evidence for a useful filter rule, not proof of the panel controller's dithering algorithm.

In PB180 grayscale mode (`B0`), [Video.cpp](../firmware/PicoGSC_Feather_052/Video.cpp) compares each new code with the previous raw code. **F3 takes the midpoint only when the absolute change equals two.** For example, 8 → 10 displays 9 and stores 10. The next 10 → 8 also displays 9. A jump from 8 to 15 displays 15 immediately. A real two-step transition can therefore show an intermediate shade for one frame.

The low four bits of the indexed output pixel retain the latest sample. Palette banks 32 and 48 show that code one shade darker or lighter as needed. This avoids a separate history frame. F0 bypasses filtering. F1 and F2 delay small changes using direction flags. A stationary checkerboard can remain visible, and intermittent flicker has been observed. Compare F0 and F3 on the same pattern.

**Image mode** applies a threshold in B1 through B15. Codes at or above the threshold become black. **Contrast** adjusts midtones with an S-curve when the palette changes. Black and white stay fixed, so contrast has no visible effect on a purely binary image. **Color** scales the palette toward the selected white point.

## Timing, memory and recovery

- The PB180 [FLM guard](../firmware/PicoGSC_Feather_052/FlmGuard.h) looks at eight DMA frame intervals. Extra edges alone no longer force a restart at plausible capture rates. Missing events, repeated short windows or extra edges with implausible cadence can still trigger recovery. The PB145B uses a separate lead check.
- After three short stream failures the bridge falls back to the line pipeline for five seconds and retries DMA. Check `q` for timeouts, stalls and recovery counts. The raw `y` probe may pick up spurious pulses.
- The capture allocation is 128,000 bytes. DVI uses 307,200 bytes in either output mode. The menu saves 436 × 292 bytes of background in the paused capture buffer. Use `R` for live heap figures.
- [NativeTiming.h](../firmware/PicoGSC_Feather_052/NativeTiming.h) changes vertical timing during blanking. The 400-line mode uses private driver fields. Monitor compatibility depends on the display and library version.
- [Settings.cpp](../firmware/PicoGSC_Feather_052/Settings.cpp) stores a versioned 16-byte record including CRC-16 in emulated EEPROM. Save compares the existing bytes before committing and reads back the result. Invalid settings fall back to defaults. A write can leave video stalled on the prototype. Its cause is still open.
