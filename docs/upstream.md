# Upstream RX baseline

NoModem: https://github.com/jonathanmuller/NoModem
Pinned revision: c47d28d62d4e1b0a96826e987c8fd857d81acecb
Upstream README identifies AGPL-3.0 and third-party licenses; retain all notices and corresponding source when distributing derivatives.

Run python tools/build_rx.py from an ESP-IDF 6.1.1 environment. This builds the separate upstream cell_scan application, not the CellShift firmware. It does not flash hardware. Upstream describes a build-time TX exclusion check; independently verify build outputs before flashing.

Acceptance: record selftest results, relative signal dB (not dBm), SNR, scan duration, and board revision. Public tower reception is unverified. Do not publish cell identity or TAC without considering location privacy.

FNK0104B display/touch pinout and flash settings remain unverified. No touchscreen driver is enabled until verified.
