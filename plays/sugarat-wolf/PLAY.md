# Black Wolf · 1.1.1

Sugarat community play 45, firmware 208. Start in [`main/apps/wolf_app.c`](main/apps/wolf_app.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

A little wolf lives on your round badge. It follows your finger and the tilt of the badge with its eyes, thinks when you tap it, gets dizzy when you shake it, jumps onto its sofa, and dozes off when left alone.

## How to play

- **Tap**: the wolf turns its head and thinks, with a bobbing question mark.
- **Double tap or shake**: it gets dizzy, with stars circling its head.
- **Hold about 0.5 s**: it jumps onto the sofa and sits down.
- **Drag or tilt**: its head and eyes follow your finger, or the direction the badge leans.
- **Leave it for 30 s**: it dozes off with floating Zs; tap or pick the badge up to wake it.
- Now and then, when it is looking straight at you, it grins.

## What's new in 1.1.0

This version replaces the 1.0.0 renderer, which played at about 12 fps:

- Every animation now has twice as many frames. An in-between pose generated with optical flow sits between each pair of original frames, so turns, the sofa jump and zooms move smoothly instead of in 10-pixel steps.
- Horizontal head turns step through those in-between poses instead of crossfading, so there is no double image.
- Frames stay as JPEG, repacked losslessly into 16-row bands that both CPU cores decode in parallel, and only the part of the screen that changed is redrawn. Every frame fits a steady 30 fps.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_wolf.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
