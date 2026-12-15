# PicoGSC

**PowerBook LCD bus to DVI on a single RP2350**  
INVENEXUS / Jan-Enrico Pabst · Feather firmware 0.5.2 · Working prototype

PicoGSC reads the digital signal that goes to the internal LCD and displays it on a modern monitor. The PowerBook still generates the picture. The Feather captures it, reconstructs the pixels and sends them out through HSTX. No Mac-side software or external PSRAM is required for the bridge.

[Download the 0.5.2 Arduino sketch](https://github.com/205084/PicoGSC/raw/refs/heads/main/downloads/PicoGSC_Feather_052.zip) · [Source](firmware/PicoGSC_Feather_052) · [Wiring](wiring.md) · [How it works](docs/firmware.md) · [Changes](CHANGELOG.md)

| System 7-style controls | Missing input |
|---|---|
| ![Phosphor palette and contrast slider](firmware/PicoGSC_Feather_052/extras/Menu.png) | ![No Signal dialog with compact Macintosh](firmware/PicoGSC_Feather_052/extras/NoSignal.png) |

These previews use the firmware renderer with simulated data.

## What works on the bench

| PowerBook | Input profile | Observed capture rate |
|---|---|---|
| 180 | 640 × 400, packed 4 bpp, 128,000 bytes | About 70 frames/s under System 7, up to 102 during boot |
| 160 | Same capture profile as the 180 | Live image tested. No separate benchmark yet |
| 145B | 640 × 400, dual-scan 1 bpp, 32,000 bytes | About 61 frames/s |

The standard output is **640 × 480 at 60 Hz**. The counters above measure input frames. An experimental 640 × 400 mode removes the borders. The 165 needs independent confirmation. The 150 and Duo series remain open work.

**Known issue in 0.5.2**  
On the prototype, Save retained the settings but the bridge sometimes needed a manual reset to resume. Let the write finish, then press Reset if the image stays stuck. Hold Menu during reset to bypass saved settings for one boot. Automatic restart after saving is still pending.

## Build and start

1. Use the Adafruit Feather RP2350 HSTX, its HSTX-to-DVI adapter and the [level-shifted input circuit](wiring.md). Check the harness for your model. The wiring guide covers the PB180. Keep the 5 V panel signals off the Feather GPIOs.
2. Install [Arduino-Pico](https://github.com/earlephilhower/arduino-pico) in Arduino IDE. Select Adafruit Feather RP2350 HSTX and Picotool. Install Adafruit DVI HSTX and Adafruit GFX. Leave PSRAM disabled.
3. Extract the sketch ZIP and open `PicoGSC_Feather_052.ino` with all sibling source files in place. Upload. The first screen is a gray ramp.
4. With the PowerBook running, press Menu twice or send `j` over USB serial at 115200 baud with LF or CR/LF. Send `q` for status and `h` for help.
5. For a grayscale test, open Monitors on the PowerBook 180 and select 16 grays. Send `B0`, `F3`, `C10` and `K12` on separate lines for a green phosphor look. Use `C0` and `K0` for neutral gray.

If compilation fails on private driver members in NativeTiming.h, set `PICOGSC_NATIVE_TIMING` to 0 in [Config.h](firmware/PicoGSC_Feather_052/Config.h) for fixed 640 × 480 output.

## Controls

| Button | Serial | Action |
|---|---|---|
| GP20 | `M` | Open, edit or confirm |
| Hold GP20 | `X` | Cancel or go back |
| GP1 | `+` | Up or increase |
| GP10 | `-` | Down or decrease. Isolate CEC first |

The menu pauses capture. **Done** resumes it. **Save** writes the profile. **Info → Factory reset → Reset** restores defaults. When changing DVI timing, confirm within 12 seconds or the firmware tries to restore the previous mode.

See the [user guide](firmware/PicoGSC_Feather_052/README.txt) for all 12 palettes, keyboard controls and recovery options. [Firmware notes](docs/firmware.md) explain profile detection, chained DMA, grayscale measurements and F3.

## Reverse engineering

<img width="330" alt="Original PicoGSC bench setup" src="https://github.com/user-attachments/assets/2b9951cd-5671-4fa5-80e9-557577b88a03" />

The [GSC bus notes](gsc-bus.md) cover the measurements behind the PB180 decoder. Thanks to the [68kMLA PowerBook reverse-engineering community](https://68kmla.org/bb/threads/powerbook-reverse-engineering-for-fun-and-no-profit.52504/) for the earlier work on Omaha2 machines.

Next steps include reliable recovery after saving, extended capture tests and a dedicated PCB. [Independent measurements are welcome](CONTRIBUTING.md). The older PicoGSC-repo.zip at the repository root is historical.

## License

Code under the [MIT license](LICENSE). Documentation and measurements are free to use with attribution appreciated. Future hardware designs are planned under CERN-OHL.
