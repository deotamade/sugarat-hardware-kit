# Zodiac Ring · 0.1.2

Sugarat community play 51, firmware 203. Start in [`main/zodiac/zd_app.c`](main/zodiac/zd_app.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Zodiac Ring turns the round badge into a daily horoscope dial. A ring of bold text turns slowly around the edge, colored by your sign's element: fire, earth, air or water.

**Reveal today's reading.** Tap the screen or pick the badge up. Your sign's constellation draws itself star by star, today's score counts up in the center, and the rim switches to today's line. After 20 seconds without activity the dial returns to its idle ring.

**Change your sign.** Long-press for one second until the ring fills. Drag the ring of 12 signs left or right, or tap a sign, and the center shows its constellation, name and dates. Use the 中 / EN pill to switch between Chinese and English. Tap the center to save, or wait 5 seconds and it saves itself. On first launch the sign picker opens directly.

**Works offline.** The reading is computed on the badge from your sign and the local date, so it needs no network and gives the same result all day. The date comes from the launcher's synced clock and time zone.

Runs as a launcher app: swipe down from the top edge for the control center, and use Exit to return to the launcher.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_zodiac.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
