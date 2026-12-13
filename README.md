# PicoGSC

PicoGSC brings the Apple PowerBook 180's internal 640 × 400 greyscale image to a DVI or HDMI monitor. An Adafruit Feather RP2350 HSTX captures the LCD bus and centres the image in a 640 × 480 output at 60 Hz.

The v0.2 prototype reached about 22 captured frames per second. Two captures of the same static boot screen matched across all 128,000 bytes. The PowerBook 180 is the machine used for these measurements. The 160 and 165 use different panels and still need independent testing.

<img width="360" alt="PicoGSC prototype" src="https://github.com/user-attachments/assets/2b9951cd-5671-4fa5-80e9-557577b88a03" />

## Build and run

1. Gather the Feather, the 22-pin Adafruit HSTX-to-DVI adapter and cable, two 74LVC245A level shifters and two 100 nF decoupling capacitors. Follow the [wiring guide](wiring.md) for the pin assignments and ground returns. The PowerBook bus runs at 5 V. Connect it to the Feather through the 3.3 V level shifters.
2. Install the [Arduino-Pico board package](https://github.com/earlephilhower/arduino-pico) and the **Adafruit DVI HSTX** library with its dependencies. Select **Adafruit Feather RP2350 HSTX**, CPU speed **150 MHz**, PSRAM size **0 MB** and upload method **Picotool**. The DVI driver configures the clocks. This sketch uses internal SRAM.
3. Open [picogsc.ino](firmware/picogsc/picogsc.ino) in the Arduino IDE and upload it. Attach the DVI adapter and monitor. With the PowerBook disconnected, the monitor should show `KEIN PB-SIGNAL`.
4. Open the serial monitor at 115200 baud. Select a newline or carriage-return line ending, send `t` and check for a grey wedge and a one-pixel checkerboard. Send `g` to resume live capture.
5. Power down before connecting the PowerBook harness. With the wiring checked, power the Feather and then the PowerBook. The bridge starts capturing automatically and runs without a serial connection.

### Command-line build

With Arduino-Pico 6.5.0, Adafruit DVI HSTX 2.1.0 and its dependencies installed, run this from the repository root:

```sh
arduino-cli compile --fqbn rp2040:rp2040:adafruit_feather_rp2350_hstx:uploadmethod=picotool,freq=150,psram=0mb firmware/picogsc
```

## PowerBook 180 bus measurements

| Signal or format | Recorded value |
|---|---|
| Frame geometry verified on the ROM boot screen | 640 × 400, 4 bits per pixel, 320 bytes per line |
| Pixel order and polarity | High nibble first. Larger values appear darker. |
| CL2 byte clock | About 15.7 MHz during the data burst. Sample on the falling edge. |
| FLM frame sync during boot | 68 Hz at 1 bit, 87.4 Hz at 2 bits, 102 Hz at 4 bits |
| FLM after the OS loads | About 69.94 Hz at each tested colour depth |
| CL1 line clock | About 40.8 kHz at 102 Hz FLM and 27.98 kHz in the 70 Hz regime |

The [bus measurements](gsc-bus.md) cover the controller, panel and verification method. Only four nibble values appeared in the recorded frames (0, 4, 8 and 14). The cause remains open.

## Serial commands

| Input | Action |
|---|---|
| `t` | Pause live capture and show the monitor test pattern |
| `g` | Toggle live capture |
| `c` | Capture one frame and report completion |
| `v` | Capture twice and compare FNV-1a hashes. Keep the image still. |
| `s` | Show capture statistics and the nibble histogram |
| `d` / `D` | Dump the first 512 bytes or all captured bytes as hex |
| `l <n>` | Dump line 0 through 399 as hex |
| `p` | Export a complete frame as ASCII PGM with raw bus values |
| `n` / `e` | Toggle nibble order or CL2 sampling edge |
| `i` | Read M_F and DISP_BLANK and estimate FLM frequency |
| `h` | Show help and current settings |

To inspect one capture, pause the bridge with `g`, send `c`, then send `s`, `d` or `p`. Save the PGM block from the serial output as `frame.pgm`. To pack it into a C header, run the [converter](pgm2h.py) from the repository root.

```sh
python3 pgm2h.py frame.pgm > frame_data.h
```

## Project status

Open work includes checking FPDATA0 and FPDATA4 on the PowerBook side, increasing capture throughput with dual-core processing, buffering the input and output frame rates, and designing a PCB. Passive/STN panel support and a replacement panel kit are longer-term goals.

See [Contributing](CONTRIBUTING.md) to report measurements and the [68kMLA thread](https://68kmla.org/bb/threads/powerbook-reverse-engineering-for-fun-and-no-profit.52504/) for the reverse-engineering discussion. The [original ZIP](PicoGSC-repo.zip) is an earlier snapshot.

## Licence

The code uses the [MIT licence](LICENSE). Documentation and measurements are free to use, with attribution appreciated. Future hardware designs are planned for release under CERN-OHL.
