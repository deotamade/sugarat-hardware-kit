# Vinyl Disc · 1.0.7

Sugarat community play 60, firmware 209. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

A round-screen record player with animated vinyl artwork and onboard music playback.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/vinyl_disc.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
