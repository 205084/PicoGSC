# PicoGSC development history

## 0.5.2 · Feather prototype

- Added 101 contrast positions from −50 to +50, with key repeat and a live palette preview. Endpoints remain fixed.
- Added explicit Save, CRC-checked settings, Menu-held startup bypass and a confirmed factory reset.
- Moved Core 1 to Arduino-Pico loop1 with a separate stack for flash coordination.
- Bench finding: settings survive reset. Output can stall after a write. Manual Reset may be required.

## 0.5.0 to 0.5.1 · Standalone controls

- Added the three-button control panel, a compact Mac No Signal screen and English serial help.
- Added 12 palette choices, a status bar toggle and an experimental 640 × 400 output preview with timed rollback.
- Reused the paused capture buffer for the menu background.

## 0.4.x · Modular firmware and sync recovery

- Split capture, profiles, worker, video, diagnostics, console and streaming into separate modules.
- Added recovery counters and a timed pipeline fallback. The PB180 guard now checks raw FLM edges against completed DMA frames over eight intervals.

## 0.3.x · Continuous capture and grayscale

- Overlapped Core 1 rendering with capture. Chained DMA halves brought PB180 capture from roughly 35 frames/s in the intermediate pipeline to about 70 frames/s in the OS. The earlier public prototype reported about 22 frames/s.
- Added PB145B dual-scan processing, grayscale comparisons and F3 filtering for two-code changes.
- Added memory reporting and diagnostic captures. The 640 × 480 output remains 60 Hz.
