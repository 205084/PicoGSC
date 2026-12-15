PicoGSC 0.5.2 for Adafruit Feather RP2350 HSTX
INVENEXUS / Jan-Enrico Pabst

Getting started
Extract the complete folder. Open PicoGSC_Feather_052.ino in Arduino IDE.
Keep every .cpp and .h file beside it. Use the same Arduino-Pico board
settings, Adafruit DVI HSTX and Adafruit GFX libraries as for 0.5.1.
Start the PowerBook. On the gray ramp, press Menu twice to start live
capture. Alternatively send j at 115200 baud with LF or CR/LF.
On first boot the output is 640 x 480, Neutral, F3, contrast 0.
Hold GP20 during reset through the test ramp for a one-time start with
defaults. This bypasses the saved profile without deleting it.

Controls
GP20  Menu / OK     GP1  Plus / Up     GP10  Minus / Down
Connect each momentary switch to GND. Internal pull-ups are enabled.
Only use GP10 with HDMI CEC disconnected. Check the adapter's CEC jumper.
With CEC connected, leave the minus switch disconnected and change
USE_MINUS_KEY to false in Config.h. Serial minus still works.
GP7 remains unused by the menu. GP9 is DISP_BLANK.

Press Menu to open, edit or confirm. Use Plus and Minus to navigate
or change values. Hold Menu for 650 ms to cancel an edit or go back.
Capture pauses while the window uses the DMA buffer as backing storage.
Choose Done to resume. Info shows frames, timeouts and free heap.
Serial equivalents are M, +, - and X. Send one command per line.

Contrast
Choose Contrast and press Menu. Tap Plus or Minus to change one step,
or hold to repeat. Press Menu to accept or hold Menu to cancel.
The range is -50 to +50. Zero reproduces the original palette.
Positive values increase midtone contrast, negative values soften it.
Black and white stay fixed. A binary picture such as PB145B or PB180
in B/W mode therefore shows no change. Try C10 and K12 in PB180 B0.
K0 returns to neutral contrast. No backlight or analog controls are used.

Save and factory reset
Confirm each edit first. Choose Save and press Menu, or send uppercase S
outside the menu. Done only closes the window. Save skips identical data.
Stored values include color, contrast, gray filter, B/W threshold, status
bar, confirmed DVI mode, mono polarity, half order, bit and nibble order,
and both image offsets. Input detection and live state are session-only.
For a factory reset select Info, then Factory reset, then change Cancel
to Reset and press Menu. This writes the default display settings.
Use q to inspect the active configuration. Lowercase s is still statistics.
If the display is unreadable after startup, hold GP20 during reset or
send S after a defaults boot to replace the saved profile.

Storage and worker
Use the standard Arduino-Pico build with its bundled EEPROM library.
Core 1 now runs via Arduino-Pico loop1 with a separate stack so that
the core can suspend it for flash programming. Capture pauses for Save.
The display may briefly lose sync. The sketch reserves the EEPROM sector
for one settings record with a version and CRC-16. If a write is interrupted,
the previous settings may be lost. Invalid records fall back to defaults.
Do not disconnect power while saving.

Color presets and white points (RGB)
C0   Neutral     255 255 255       C6   Soft Blue   227 242 255
C1   Warm        255 254 240       C7   Lavender    241 233 255
C2   Cream       255 251 217       C8   Rose        255 232 231
C3   Warm Sage   251 255 238       C9   Amber       255 186  78
C4   Ivory       255 249 230       C10  Phosphor    128 255 151
C5   Mint        232 255 237       C11  Ice         204 253 255
All tones preserve black. Change DEFAULT_TINT in Config.h for startup.
PB180 uses B0 for grayscale or B1 through B15 for a binary threshold.
In grayscale, F3 averages two-level transitions. F0 disables filtering.
PB145B provides polarity and dual-scan half order in the same menu.

DVI output
640 x 480 centers all 640 x 400 source pixels with 40 rows above and below.
640 x 400 uses the entire active area at 1:1 and hides the status bar.
Select DVI output, press Menu, then Plus or Minus. Press Menu again
within 12 seconds to keep the preview. Otherwise the firmware tries to
restore the previous timing. Hold GP20 at reset to recover 640 x 480.
This experimental option uses private HSTX driver fields in NativeTiming.h.
It retains horizontal timing, clock and framebuffer size, with 449 total
lines and 49 inactive lines. Monitor recognition and scaling may vary.
If your driver lacks these fields, set PICOGSC_NATIVE_TIMING to 0 in
Config.h to build with fixed 640 x 480. Switching then shows Output unavailable.

Serial shortcuts
N previews No Signal until j resumes live video. Actual signal loss in
live mode triggers automatic detection retries. t shows the test ramp.
j starts continuous DMA, j0 selects the pipeline, g stops or starts
sequential capture. q reports status, R reports memory, h lists commands.
m0 selects automatic detection, m1 forces PB180 and m2 forces PB145B.
Use a to detect, y to measure FLM and s to inspect statistics.
EXTRA_DIAGNOSTICS in Config.h enables d, D, l, p, v, V and z.

Validation
Host tests with simulated hardware checked all contrast steps, cancel,
save and reload, duplicate saves, corrupt records, write failure, startup
bypass, reset confirmation and DVI preview rollback. The previews use
simulated data. An Arduino board build and physical tests are pending.

Hardware checklist
1. Check both panels with j and q. Compare free heap with R.
2. With PB180 in B0, try C10, K12 and S. Wait for Settings saved.
3. Power cycle, check q and start capture. Verify F3 and video stability.
4. Save 640 x 400 only after testing it. Check GP20 bypass after reset.
5. Cancel a factory reset, then confirm one and verify defaults after boot.
