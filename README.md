# CellShift

![Animated CellShift radar](docs/assets/radar.svg)

![Stage](https://img.shields.io/badge/stage-LAB-orange) ![Target](https://img.shields.io/badge/target-ESP32--S3-blue) ![RF](https://img.shields.io/badge/RF-receive%20only-green)

**A touchscreen-first cellular research platform for the Freenove FNK0104B.**

CellShift aims to integrate experimental NoModem radio research with portable diagnostics and conventional host interfaces. It is not a certified cellular modem, and does not provide free cellular service.

## Architecture

![Animated receive pipeline](docs/assets/data-flow.svg)

The diagrams are conceptual animations, not live measurements.

| Mode | Planned capability | Status |
|---|---|---|
| Scanner | LTE discovery and signal diagnostics | Pending integration |
| USB modem | Serial AT commands and telemetry | Planned |
| Embedded | UART control | Planned |
| Hotspot | Future authorized cellular routing | Disabled |

## Hardware

Primary target: Freenove FNK0104B, 2.8-inch ESP32-S3 touchscreen. Display, touch, SD, battery and pin mapping must be verified against the exact board revision. Native RF frequency coverage is not assumed; US LTE band compatibility is unverified.

## v0.1.0 RX acceptance

- [ ] Pin upstream NoModem revision and verify licensing.
- [ ] Verify board schematic and ESP-IDF toolchain.
- [ ] Compile receive-only firmware with transmit paths excluded.
- [ ] Bring up display, touch and USB diagnostics.
- [ ] Validate RF reception against a known signal.
- [ ] Add SD logging and UART interface.
- [ ] Add Windows configuration utility.
- [ ] Publish test results and versioned LAB artifacts.

## Safety and limitations

No cellular transmission, attachment, internet connectivity or carrier compatibility is implemented. Do not transmit on public cellular frequencies. Future transmit experiments require an authorized controlled RF environment. No SIM card does not mean no authentication or subscription.

## Development

The active branch is `lab/v0.1.0-rx`. No production release or merge without owner approval. No flashable firmware is available yet.

## References

- [NoModem article](https://circuitdigest.com/news/nomodem-turns-a-5-esp32-s3-into-a-working-4g-lte-cellular-modem-with-no-sim-card)
- [ESP-IDF documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/)

Upstream source and license verification remain required before importing code.
