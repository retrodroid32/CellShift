# Firmware bring-up

From an installed ESP-IDF shell: `cd firmware`, `idf.py set-target esp32s3`, `idf.py build`. No build has been verified yet. USB serial console is the initial transport. Mode selection changes control state only. No RF driver, display driver, UART routing, or hotspot is implemented. No radio initialization is performed by application code. Verify board revision and upstream before adding hardware drivers.
