# Pocket Bird · 0.1.1

Sugarat community play 28, firmware 192. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

# Pocket Bird

A pixel-style pipe-dodging mini game on the round screen.

## How to play

- Press **Play** to start, then **tap the screen** to flap; holding counts as a single flap
- Each pipe you pass scores 1 point; every 5 points raises the speed by one level, up to level 8
- Hitting a pipe, the top, or the ground ends the run; **Try again** starts a new one right away
- Your best score (up to 9999) is saved automatically and survives restarts

## Details

- Swiping down from the top edge opens the control center and pauses the game; tap **Resume** after closing it. The game also pauses when the screen sleeps, so the bird never falls while you are away
- Physics runs on a fixed time step, so flight feels the same regardless of frame rate
- Fully offline, silent, with an English UI

Flight and pipe rules are adapted from the Apache-2.0-licensed upstream Flappy example; the pixel bird, round-screen UI, and saving are maintained by Sugarat.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_bird.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
