# Sugarat Radio · 0.1.3

Sugarat community play 21, firmware 196. Start in [`main/apps/ui_radio.c`](main/apps/ui_radio.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

## About

Sugarat Radio turns the Sugarat round-screen badge into a desktop internet radio. It offers 13 skins, lets you browse US stations, switch regions, play MP3/AAC broadcasts and set a sleep timer.

## First use

On first launch it opens an English Wi-Fi setup page. After connecting, pick a station and start playing; actual station availability depends on your network, the stream address and regional restrictions.

## Open source and building your own

The source link opens the Sugarat Radio project at kit v0.3.17 (Radio source 0.1.3, with the launcher's Wi-Fi setup). To make your own, download the release attachment sugarat-radio.tar.gz: it is a standalone ESP-IDF 5.5.4 project with LVGL and every component the radio uses, so the build downloads nothing. Read its PLAY.md, README.md and VALIDATION.md before changing it.

## Firmware file

The release file app.bin is the radio's ESP-IDF application image (3,383,936 bytes). The bootloader, partition table and boot selection are shared Sugarat platform components supplied by the installer and are not distributed with the play. Installing through the multi-app launcher, the radio needs 3.31 MiB of application space. The source and license files are provided in the open-source repository.

## Verification status

Build, desktop tests, and application write, startup and screen checks on one device are recorded; on-device acceptance of Wi-Fi setup, audio, touch, sleep and continuous playback is still to be done. The cover is a desktop preview.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_radio.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
