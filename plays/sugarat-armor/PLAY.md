# Armor Fly

Armor Fly

Community play: Sugarat 玩法社区 #49 (`sugarat_armor`), published version 0.1.13.
Source version in this directory: 0.1.13.

## About the play

Install Sugarat Armor on your badge from this play, then select **Open game** on your computer. Select **Connect Sugarat** and choose **Sugarat Armor**. Hold the badge screen up, with the edge marked **TO SCREEN** facing the computer, and fly as soon as it connects: the badge lying flat is neutral, with no calibration step. Lift that edge to climb, lower it to descend, or lower either side to turn. Tap the reactor core in the centre of the badge to cycle overhead, chase, and helmet cameras. The game also supports keyboard play.

## Requirements

SDGOODS ESP32-S3 360×360 round badge.

## Make your own (做同款)

1. Download the attachment `sugarat-armor.tar.gz` of release `v0.3.14`: https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-armor.tar.gz. It is this folder plus every shared component it uses, including LVGL; nothing else needs to be downloaded. From a repository checkout, `python3 scripts/kit.py export-play --id sugarat-armor --directory <new-folder>` writes the same project.
2. Make the requested changes in that standalone project. Keep the components, partition table and license files; do not start from the basic template instead.
3. Raise the version in `version.txt` (and `PROJECT_VER` when CMakeLists.txt sets it).
4. Build with ESP-IDF 5.5.4 for `esp32s3`. The application image is `build/sugarat_armor.bin`; it is the only file to install.
5. Install the application image through the Sugarat desktop app or a launcher slot. Never change the device partition table or reuse a historical flash address.

Report compilation, desktop preview, written-byte verification, startup and physical behavior separately.
