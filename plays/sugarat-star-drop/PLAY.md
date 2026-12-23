# Star Drop

Looking for a Tetris-style falling block puzzle? Star Drop adds a five-cell star, a tiny corner and chain bonuses to a 10 × 16 board. Try asking “我想玩俄罗斯方块” or search for “俄罗斯方块”.

Community play: Sugarat 玩法社区 #92 (`sugarat_star_drop`), published version 0.1.1.
Source version in this directory: 0.1.1.

## About the play

Look for the five-cell star and the tiny three-cell corner in each shuffled set. The outline shows where your piece will land. Check NEXT to plan your next move. Every ten lines, the level rises. Falling speed increases up to level 13.

Tap to start. Tap left or right to move one cell, or drag sideways to move several. Tap the center to rotate clockwise. Hold the center to speed up, or swipe down quickly to land immediately. Start gestures away from the top and bottom edges.

Press the side key to pause or resume. When running under the launcher, hold the key until EXIT appears at 1.2 seconds and release before 2 seconds to return. Holding for 2 seconds powers off the badge. Tap after game over to retry. Scores last one round.

Listen for a soft tick as you move, a rising pair of notes when you rotate, and a longer chime on consecutive clears. Set the badge volume to zero to mute effects.

## Requirements

Sugarat ESP32-S3 badge with a 360 × 360 round touchscreen and a compatible launcher. Plays offline.

## Make your own (做同款)

1. Download the attachment `sugarat-star-drop.tar.gz` of release `v0.3.18`: https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.18/sugarat-star-drop.tar.gz. It is this folder plus every shared component it uses, including LVGL; nothing else needs to be downloaded. From a repository checkout, `python3 scripts/kit.py export-play --id sugarat-star-drop --directory <new-folder>` writes the same project.
2. Make the requested changes in that standalone project. Keep the components, partition table and license files; do not start from the basic template instead.
3. Raise the version in `version.txt` (and `PROJECT_VER` when CMakeLists.txt sets it).
4. Build with ESP-IDF 5.5.4 for `esp32s3`. The application image is `build/sugarat_star_drop.bin`; it is the only file to install.
5. Install the application image through the Sugarat desktop app or a launcher slot. Never change the device partition table or reuse a historical flash address.

Report compilation, desktop preview, written-byte verification, startup and physical behavior separately.
