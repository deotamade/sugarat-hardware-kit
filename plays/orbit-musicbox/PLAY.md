# Orbit Music Box · 1.1.1

Sugarat community play 61, firmware 210. Start in [`main/apps/ui_orbit.c`](main/apps/ui_orbit.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

A motion-responsive music box with built-in melodies and a star collection that saves on the device.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/orbit_musicbox.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
