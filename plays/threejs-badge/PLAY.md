# threejs.paris Conf Buddy · 0.1.1

Sugarat community play 40, firmware 199. Start in [`main/apps/threejs_badge.cpp`](main/apps/threejs_badge.cpp). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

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

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/threejs_badge.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
