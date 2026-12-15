# Testing PicoGSC

Independent bench results are especially useful for the PowerBook 160 and 165, long PB180 runs and recovery after saving. Please open a GitHub issue or reply in the [68kMLA discussion](https://68kmla.org/bb/threads/powerbook-reverse-engineering-for-fun-and-no-profit.52504/).

## A reproducible report

1. Record your PowerBook model, OS, Monitors depth, Feather board, Arduino-Pico and Adafruit DVI HSTX versions, DVI timing, display and firmware revision. The [wiring guide](wiring.md) describes the PB180 harness only.
2. Send `j`, then `q` and `R` at 115200 baud. Include the output and how long capture ran. Separate boot rates from desktop rates.
3. On a static PB180 screen use `B0`, then compare `F0` with `F3`. Run `s` for a histogram and `V` for changes against a reference. Include any RXSTALL flags. Lowercase `v` compares hashes. Temporal changes can give different hashes on a static desktop.
4. For a sync report, add `y` and another `q`. Describe cable routing and whether the symptom changes with the displayed pattern. Diagnostics can interrupt capture.
5. For a Save issue, record whether serial still answers `q`, whether the display loses sync, and whether the profile returns after manual reset. Wait for writes to finish before resetting.

For code changes, keep the Arduino sketch and its modules together. Include the smallest test that demonstrates the change. Label simulated results and physical measurements separately.
