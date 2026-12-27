# Lunch Shuffle · 0.1.7

Sugarat community play 35, firmware 195. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

# Lunch Shuffle

Shake your badge to pick one of ten lunches. Pixel-art dishes roll by with slowing 8-bit ticks, then a short chime reveals the result.

After the reveal, shake again or tap anywhere on the screen for a different dish. The next draw leaves out the previous result. Adjust the volume in the badge's Control Center.

The meal list, artwork, and sounds are built in. The play runs offline.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_lunch.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
