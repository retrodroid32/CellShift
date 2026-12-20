# CellShift

![Animated CellShift radar](docs/assets/radar.svg)

![Stage](https://img.shields.io/badge/stage-LAB-orange) ![Target](https://img.shields.io/badge/target-ESP32--S3-blue) ![RF](https://img.shields.io/badge/RF-receive%20only-green)

## Freenove FNK0104B • v0.2.1 LAB

[Web installer](https://retrodroid32.github.io/CellShift/) · [Versioned builds and corresponding source](https://github.com/retrodroid32/CellShift/releases)

Choose **FNK0104B touchscreen scanner** for the 2.8-inch 16 MB ESP32-S3. Check that the installer shows v0.2.1-lab or later. Back up before flashing. Installation can erase data. Recovery is the headless scanner and leaves the LCD blank.

**New in v0.2.1** — Tap **SCAN 2 + 66** on the ready screen to check 1930.0–1990.0 MHz and 2170.1–2200.0 MHz in sequence. The progress bar covers all 901 tuning points. Results from both bands stay together. SCAN repeats the pair. Use − for Band 2 or + for Band 66 to return to single-band mode. The USB equivalent is `scan 2+66`.

1. Confirm the version on the portrait display. Run SELFTEST and check for 30/30 correct and zero false detections.
2. Select Band 2 with + or − and tap SCAN. STOP takes effect between tuning points. Tap a result to see the next cell. Signals are relative dB.
3. Try Band 66 (2170.1–2200 MHz in this scanner). The upstream band map assigns overlapping channels to the first match. Band 4 has no independent preset. SKIP counts tuning failures and PLL counts matching log formats only.

![Receive pipeline](docs/assets/data-flow.svg)

The animation is conceptual. The touchscreen shares the receiver task with the USB console. The standalone control firmware under firmware/ is a separate prototype. No cellular transmission, attachment, routing or internet access. The headless baseline detected live cells on the board. The user confirmed display and touch on [v0.2.0-lab.8.1](https://github.com/retrodroid32/CellShift/releases/tag/v0.2.0-lab.8.1). The paired scan still needs hardware validation.

### Build

From a clean ESP-IDF 6.1.1 shell run `python tools/build_rx.py` followed by `python tools/build_touch.py`. The second command applies [the integration patch](touch/scanner.patch) to a separate checkout and compiles [panel.c](touch/panel.c). The existing post-link TX check stays enabled. The touch image is in `.upstream/Touch/apps/cell_scan/build`. Each workflow build records the run and attempt on the device, website and release.

Based on [NoModem](https://github.com/jonathanmuller/NoModem/tree/c47d28d62d4e1b0a96826e987c8fd857d81acecb) with its AGPL and third-party notices in the included source. [Board wiring](https://github.com/retrodroid32/SquachWatch-CYD/blob/master/docs/PINOUT.md). Development stays on LAB branches.
