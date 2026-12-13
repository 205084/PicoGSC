# Contributing

The most valuable contribution right now is **independent verification**.

To reproduce the test on a PowerBook 180:

1. Follow [`wiring.md`](wiring.md) — the pinout there is from my own
   harness, so double-check against yours before soldering.
2. Flash the firmware, run `v` on a static screen. Matching FNV-1a hashes show that the two captures agree.
3. Run `s` and report the nibble histogram. **Especially interesting:** do you
   also see only 0/4/8/14, or do odd values appear? Include the test image or describe its grey levels.

If you have a **160 or 165** (passive matrix FSTN rather than active matrix),
your numbers will likely differ — please report them anyway. The mode-dependent
FLM behaviour in particular deserves more data points.

## What would help most

- 5 V-side confirmation of the FPDATA0/FPDATA4 finding
- A real datasheet for the Chips & Technologies 65210
- Independent FLM measurements at 1, 2 and 4 bits during boot and after OS startup
- Confirmation of the frame geometry with the OS loaded (it was verified on the
  ROM boot screen; the OS mode is assumed identical but unverified)

## Reporting

Open an issue, or post in the
[68kMLA thread](https://68kmla.org/bb/threads/powerbook-reverse-engineering-for-fun-and-no-profit.52504/).
Please include which machine, which mode, and how you measured.

## Code

Firmware comments are currently in German; translation is welcome. Keep the
measured specification in `gsc-bus.md` as the single source of truth —
if a number changes there, change it in the sketch header too.
