# Star Drop · 0.1.1

Sugarat community play 92, firmware 182. Start in [`main/game.c`](main/game.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Look for the five-cell star and the tiny three-cell corner in each shuffled set. The outline shows where your piece will land. Check NEXT to plan your next move. Every ten lines, the level rises. Falling speed increases up to level 13.

Tap to start. Tap left or right to move one cell, or drag sideways to move several. Tap the center to rotate clockwise. Hold the center to speed up, or swipe down quickly to land immediately. Start gestures away from the top and bottom edges.

Press the side key to pause or resume. When running under the launcher, hold the key until EXIT appears at 1.2 seconds and release before 2 seconds to return. Holding for 2 seconds powers off the badge. Tap after game over to retry. Scores last one round.

Listen for a soft tick as you move, a rising pair of notes when you rotate, and a longer chime on consecutive clears. Set the badge volume to zero to mute effects.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_star_drop.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
