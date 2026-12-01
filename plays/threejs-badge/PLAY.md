# threejs.paris Conf Buddy

The threejs.paris conference badge on Sugarat: a Conf Buddy that looks around, Three.js animations, four round-screen mini-games, a schedule, a QR business card, badge encounters and a hatchable pet family.

Community play: Sugarat 玩法社区 #40 (`threejs_badge`), published version 0.1.0.
Source version in this directory: 0.1.0.

## About the play

A port of the threejs.paris conference badge firmware to the Sugarat round screen.

## What's inside

- **Conf Buddy**: a glowing sphere character that looks around, blinks and reacts when another badge is nearby.
- **Play**: Snake, Pong, Sphere Run and Roundtris (a circular Tetris). High scores are kept and shared on the Leaderboard.
- **Watch**: Conf Buddy, Snake, Disco, Globe, Three Conf, DVD, Points, Warp, Solar System and your own photo. Turn on Auto cycle in More to rotate them every 15 seconds.
- **Meet**: a conference Schedule, your QR business card, Encounters (who you met and how often), the Leaderboard and Hatch.
- **More**: Draw and Setup over the badge's Wi-Fi hotspot, Auto cycle and Settings.

## Controls

- Tap a home bubble or a list row to open it. Swipe up or down to scroll a list.
- Swipe from left to right to go back one level from any page.
- On Conf Buddy, tap the middle to open the home bubbles; swipe sideways to change the animation.
- In games, hold the left or right side to steer and tap the middle for the action. Swipe quickly from left to right, or hold the middle for two seconds, to quit.
- Swipe down from the top edge for the Sugarat control center.

## Getting started

1. Open More > Setup (WiFi). Join the badge's hotspot from your phone (password `threejs2026`; if no page opens, browse to 192.168.4.1) and set your name, company, message, colours and an optional QR link and photo.
2. Give every badge a different name, then leave two badges on Conf Buddy next to each other: their buddies react and an encounter is recorded. Radios wake for 3 s every 12 s, so this can take up to about 20 s.
3. Hatch: on both badges open Meet > Hatch > Pair nearby, pick each other and confirm the matching 6-digit code. Do the three activities, choose Make an egg, then keep the egg on screen in Family for 30 minutes and tap the middle to hatch it.
4. Settings (More > Settings, PIN `2010`): avatar, encounter distance, screen rotation and battery.

## Requirements

A Sugarat round-screen badge. Encounters, Leaderboard and Hatch need two or more badges running this play, each with its own name set in More > Setup (WiFi). Setup and Draw need a phone that joins the badge's Wi-Fi hotspot (password threejs2026).

## Make your own (做同款)

1. Download the attachment `threejs-badge.tar.gz` of release `v0.3.14`: https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/threejs-badge.tar.gz. It is this folder plus every shared component it uses, including LVGL; nothing else needs to be downloaded. From a repository checkout, `python3 scripts/kit.py export-play --id threejs-badge --directory <new-folder>` writes the same project.
2. Make the requested changes in that standalone project. Keep the components, partition table and license files; do not start from the basic template instead.
3. Raise the version in `version.txt` (and `PROJECT_VER` when CMakeLists.txt sets it).
4. Build with ESP-IDF 5.5.4 for `esp32s3`. The application image is `build/threejs_badge.bin`; it is the only file to install.
5. Install the application image through the Sugarat desktop app or a launcher slot. Never change the device partition table or reuse a historical flash address.

Report compilation, desktop preview, written-byte verification, startup and physical behavior separately.
