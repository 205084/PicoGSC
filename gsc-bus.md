# The PowerBook 180 GSC panel bus

Everything here was **measured**, not taken from documentation — Apple never
published the electrical interface of this bus. Corrections and independent
confirmations are very welcome.

Equipment used: gusmanb RP2350-based logic analyser, Voltcraft DOV-1004
(rebadged Rigol DHO, 12-bit, 100 MHz, 4 ch), and finally the capture firmware
in this repository.

---

## 1. The chip

The **GSC (Gray Scale Controller)** is the display controller in the PowerBook
160/165/180. Apple names it in the 160/180 Developer Note but documents it only
at framebuffer level (128 KB VRAM, 16 bit wide, byte-addressable, 1/2/4 bit
modes, framebuffer base at `$6000 0000`). Reportedly it is a **Chips &
Technologies 65210** — worth chasing for a real datasheet.

The earlier PowerBooks (100, 14x, 170) use *Omaha2* instead, called the DDC
(Display Driver Chip) in the 140/170 Developer Note. Omaha2 is comparatively
well understood by the community because schematics with the interconnect
pinout exist. **No such schematics exist for the 16x/180.**

The Service Source confirms the parts are not interchangeable: the 180 uses
display 661-0748, cable 630-6273, inverter 922-0024 — all different from the
160/165 FSTN units.

---

## 2. Signals on the 26-pin interconnect

| Signal | Direction | Function |
|---|---|---|
| FPDATA[0..7] | GSC → panel | pixel data, 2 pixels per byte, 4 bpp |
| CL2 | GSC → panel | byte clock (often called the dot clock) |
| CL1 | GSC → panel | line clock |
| FLM | GSC → panel | first line marker, i.e. frame sync |
| M_F | GSC → panel | AC drive / frame polarity. Measured static high. |
| DISP_BLANK | GSC → panel | data valid |
| STN_MODE | → GSC | panel identification strap, **input to the GSC** |
| GND | — | several pins (1, 4, 7 among others) |

The names follow the conventions used in the 140/170 schematics and the general
Sharp/Hitachi flat-panel interface family.

**STN_MODE tied to GND** makes the machine initialise video with no panel
attached — extremely useful for bench work, and it keeps the fragile original
panel out of the test setup.

---

## 3. Timing

Frame geometry and blanking below were verified on the ROM boot screen.

| Parameter | Value |
|---|---|
| Resolution | 640 × 400 |
| Colour depth | 4 bpp linear — **not** dual-scan |
| Bytes per line | 320 (exact) |
| Lines per frame | 400 (exact) |
| Vertical blanking | **none** |
| Framebuffer | 128,000 bytes |
| CL2 during burst | ~15.7 MHz |
| CL2 line average at 102 Hz FLM | 13.06 MHz |
| Burst length | ~20.4 µs |
| CL1 at 102 Hz FLM | ~40.8 kHz |
| Logic level | 5 V |

CL2 derives from a 31.3344 MHz GSC oscillator divided by two.

### FLM is mode-dependent
| Operating state | FLM frame sync |
|---|---|
| ROM boot, stored depth 1 bit | 68 Hz |
| ROM boot, stored depth 2 bits | 87.4 Hz |
| ROM boot, stored depth 4 bits | 102 Hz |
| OS loaded, all tested depths | ~69.94 Hz |

CL1 measured ~27.98 kHz in the 70 Hz regime and ~40.8 kHz at 102 Hz.
The CL2 burst rate stayed constant while the gaps between bursts changed.
The same timings were observed at CPU speeds of 16 and 33 MHz. The
[original discussion](https://68kmla.org/bb/threads/powerbook-reverse-engineering-for-fun-and-no-profit.52504/)
covers the DB-Lite driver and the discrepancy in its source comments.

---

## 4. Data format

- One byte carries **two pixels**, 4 bits each.
- Sampling on the **falling CL2 edge** (Sharp convention) is correct — verified
  on the first attempt.
- High nibble first — verified against the actual panel image, not assumed.

### Polarity

**A higher nibble value means darker.** This is the correct convention from
QuickDraw's perspective, and the panel implements it faithfully. Modern display
formats expect the opposite, so the inversion belongs on the output side, not
in the bus data. PicoGSC handles it in the display palette and keeps captured
data raw.

### The LSB finding — preliminary

The captured frames contained only **0, 4, 8 and 14**. Bit 0 of each
nibble stayed low in this sample. If that bit always stays low, at most
eight different codes are possible. The captures establish four observed codes.

The behaviour of FPDATA0 and FPDATA4 on the PowerBook side of the level
shifters still needs verification with a test image that exercises the odd
codes. Comparing both sides would help distinguish the source data from a
wiring problem.

---

## 5. Panel architecture (from component inspection)

Deduced by examining the panel PCB, not from documentation:

- **6× Toshiba T6A40** — row/gate drivers, 68 outputs each → 6 × 68 = 408 rows
- **6× TAB-bonded custom dies marked A37E7** — column/source drivers
- **4× µPC4064G** (NEC dual J-FET op-amps) = 8 amplifiers, paired with 16 small
  transistor buffer stages → generates **16 analogue grey reference levels**,
  matching the 180's 16-shade spec
- **74HC4050** buffers the incoming signals, **74HC174** latches pixel data —
  the presence of 74HC logic confirms the 26-pin bus is **digital**, not analogue
  video
- **LM358** and factory-sealed trimmers set the reference ladder

So: the flex carries digital data, the panel generates 16 reference voltages
locally, and the source drivers select among them per pixel.

---

## 6. Verification method

The capture chain was proven rather than assumed:

1. Passive continuity mapping to identify ground and power pins
2. DC level measurement at idle
3. Dynamic classification via clock-ratio analysis — dot : line : frame ratios
   are far more reliable than absolute frequency estimates
4. Data-line identification through known test patterns
5. **Byte-exact verification:** two independent full-frame captures of a static
   screen, compared byte by byte → **zero differing bytes** across 128,000 bytes.
6. Export as PGM and visual comparison against the internal panel — the 1-pixel
   checkerboard dithering of the System 7 desktop survives intact, which only
   happens if byte clock, sampling edge and nibble packing are all correct.
