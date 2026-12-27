# lz Real-Time 3D Character · 1.0.1

Sugarat community play 22, firmware 206. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

## About

lz is a 3D character rendered in real time on the Sugarat round-screen badge: an 800-triangle model, a 256×256 texture and skeletal animation at about 30 frames per second. Every boot first plays an intro animation with sound, then transitions to the 3D character.

## Controls

Drag left or right to turn a full 360°, with inertia after you let go; drag up or down to tilt, which springs back on release; tap to play the hello, listen and talk animations in turn; swipe down from the top to open the control center.

## Firmware file

The release file is an ESP-IDF application image (2,884,656 bytes). The bootloader, partition table and boot selection are shared Sugarat platform components supplied by the installer. Installing through the multi-app launcher needs 2.81 MiB of application space.

## Verification status

Runs as single-app firmware on one device; the boot animation, touch turning and animation playback work. Installing as a launcher app and returning to the launcher are still to be confirmed by testing.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/lz_3d.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
