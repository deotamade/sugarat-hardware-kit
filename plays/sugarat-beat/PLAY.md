# Sugarat Beat · 0.1.4

Sugarat community play 36, firmware 190. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Sugarat Beat is an offline rhythm jumper for the Sugarat round badge. The sea urchin bounces across dark cylinders to Kinetic Circuit, an original 30-second electronic track at 120 BPM. Green light marks the moment to tap. A long jump clears the marked gap and gives the urchin a short chirp.

Tap to start. After the two-beat count-in, tap around the landing beat when TAP NOW appears to jump over the next gap. The course has 18 hazards. If you miss, tap once to start over. Swipe down from the top to open the volume control.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_beat.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
