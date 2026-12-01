# Sugarat Cover

Sugarat Cover

Community play: Sugarat 玩法社区 #31 (`sugarat_cover`), published version 0.2.3.
Source version in this directory: 0.2.3.

## About the play

Sugarat Cover

## Requirements

SDGOODS ESP32-S3 360×360 round badge.

## Make your own (做同款)

1. Download the attachment `sugarat-cover.tar.gz` of release `v0.3.14`: https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-cover.tar.gz. It is this folder plus every shared component it uses, including LVGL; nothing else needs to be downloaded. From a repository checkout, `python3 scripts/kit.py export-play --id sugarat-cover --directory <new-folder>` writes the same project.
2. Make the requested changes in that standalone project. Keep the components, partition table and license files; do not start from the basic template instead.
3. Raise the version in `version.txt` (and `PROJECT_VER` when CMakeLists.txt sets it).
4. Build with ESP-IDF 5.5.4 for `esp32s3`. The application image is `build/sugarat_cover.bin`; it is the only file to install.
5. Install the application image through the Sugarat desktop app or a launcher slot. Never change the device partition table or reuse a historical flash address.

Report compilation, desktop preview, written-byte verification, startup and physical behavior separately.
