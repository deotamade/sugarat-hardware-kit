# Sugarat Star Drop

English | [中文](README.zh.md)

Star Drop is an offline 360 × 360 round badge game. A shuffled set of nine pieces includes a five-cell star and a three-cell corner. Each drop scores two points per hard-drop row. Clearing N rows adds (100 × N² + 50 × preceding consecutive scoring placements) × current level. Every ten rows raise the level. Scores last one round.

Tap to start, resume or retry. Tap the outer 30% on either side to move one cell or the middle 40% to rotate clockwise. Drag horizontally by 24 pixels per cell. Hold the middle for 280 ms to accelerate until release. Swipe down 56 pixels within 320 ms to land immediately. Start touches outside the top and bottom 50 pixels reserved for system gestures. A short key press toggles pause. Release at the EXIT prompt (1.2 to under 2 seconds) to return to the launcher or reset a standalone game. At 2 seconds the board shuts down.

Ten short synthesized effects cover movement, rotation, landing, hard drops, line clears, chains, start, pause, resume and game over. The badge follows system volume. The host check exports sounds.wav. Speaker output remains unverified on hardware.

## Local builds

From this directory, run `sh desktop.sh` with SDL2 and a C compiler on macOS. Open `out/Star Drop.app`. Use the mouse for touch, Space for the key and Escape to quit. Run `sh tests/check.sh` with Clang and Pillow for sanitizer checks and deterministic frame exports in the same output directory.

With ESP-IDF 5.5.4 active, run `idf.py -B "$PWD/out/build" build`. This app uses the shared board and launcher components in `components`. The application image is `sugarat_star_drop.bin` in the build directory. Only use a compatible application slot after checking the target partition table. Desktop tests and compilation leave physical input, display and launcher return unverified.
