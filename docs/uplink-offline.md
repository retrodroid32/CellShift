# Offline uplink checks

This branch leaves the touchscreen scanner and its no-transmit link check intact. No connection to an ESP32, radio, SIM or network is used by the test.

From the repository root, with Python 3 and a C compiler on Linux, run

```sh
git clone https://github.com/jonathanmuller/NoModem .upstream/NoModem
git -C .upstream/NoModem checkout --detach c47d28d62d4e1b0a96826e987c8fd857d81acecb
python3 tools/check_uplink.py
```

Skip the Git steps if the pinned checkout from the RX build already exists. The script checks the upstream source digest, compiles the unmodified sequence functions with host replacements for headers and the vector multiply, and runs 30 groups × 12 cyclic shifts × 2 widths. It checks one fixed 12-element vector, unit magnitude, phase shifts and orthogonality to the unshifted sequence. Larger allocations are outside this test.

Passing these checks only validates reference signal math on the host. It provides no measurement of ESP32 timing, output power, radio quality, network authentication or attachment. See the [upstream lab setup](https://github.com/jonathanmuller/NoModem/blob/c47d28d62d4e1b0a96826e987c8fd857d81acecb/docs/getting-started.md#with-a-lab).
