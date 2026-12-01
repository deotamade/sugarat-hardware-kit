---
description: "Build and verify the threejs.paris badge port for SDGoods."
---

# threejs.paris badge for SDGoods

English | [中文](README.zh.md)

The application uses the original badge's 360×360 renderer, Conf Buddy avatars, Watch animations, and Snake, Pong, Sphere Run and Roundtris. Meet includes the original QR code, schedule, encounters and leaderboard. More opens the original phone Setup and Draw pages through the badge's Wi-Fi access point. The [pinned source and notices](upstream.json) identify the imported code and assets; embedded fonts retain their original ownership. This build is for internal device testing.

## Touch and installation

Tap a home bubble, list row or Settings row to open it; swipe up or down to scroll a list, or tap above or below its rows to move three rows. Swipe from left to right on any page except Conf Buddy and the Watch animations to go back one level; Back leaves the avatar picker without saving and keeps the shown Rotate and Proximity values. On the Watch animations swipe left or right to change the animation. On other paged screens such as Schedule, Leaderboard, Hatch and the avatar picker, swipe from right to left or upward for the next page and downward for the previous one; the Schedule arrows page too. Elsewhere, and on PIN digits, the left, middle and right thirds send the original Previous, Select and Next buttons; tap the highlighted PIN digit to count it up. Games keep the press-and-hold thirds: hold a side in Pong to move continuously, tap the center to act in Sphere Run and Roundtris, and hold the center for two seconds or swipe quickly from left to right to exit a game. After a game ends, tap the right side to play again or the middle to leave. Swipe down from the top edge for the SDGoods control center. The control center owns power and launcher return; Settings > App install does not modify flash.

Build with ESP-IDF 5.5.4 using `idf.py build`. Install only `build/threejs_badge.bin` through the SDGoods application installer after confirming the target layout and free slot space. Do not run the generated whole-device flash command on an existing launcher installation. The application does not change the partition table or the existing Sugarat Pocket Companion save.

## Encounters and hatching

Set a different name on each device in More > Setup, then display Conf Buddy on both devices. If the phone does not open the setup page after joining the badge Wi-Fi, open `http://192.168.4.1`. The original example photos are not packaged. My Photo requires the device's application-data filesystem.

Conf Buddy sends the original ESP-NOW identity and scores on channel 1. The 3-second radio window starts immediately on entering Conf Buddy, then selects a slot in each 12-second period to avoid fixed nonoverlapping windows. An encounter triggers the original reaction and adds to history. A received score can update the leaderboard even when it does not trigger a reaction.

Meet > Hatch is an extension, not a feature of the original badge. On both devices open Pair nearby, select the other badge and confirm the matching six-digit code. Complete the three activities, then select Make an egg on both devices. Open Family and keep the egg page visible for 30 minutes of foreground time. Tap the center when ready to hatch. An interrupted save can be completed by meeting the same Buddy again. Only the original encounter broadcast is interoperable with upstream firmware; it does not request or grant eggs.

## Verification

Build the host tests with `cmake -S tests -B build-host -DBADGE_UPSTREAM_DIR=/path/to/firmware-badge`, then run `cmake --build build-host` and `ctest --test-dir build-host --output-on-failure`. Set the checkout to the commit in [upstream.json](upstream.json) for pixel comparisons. The tests compare nine captured screens and cover family records, simulated two-endpoint recovery and compact NVS. They do not exercise a physical LCD, touch sensor, phone Wi-Fi or ESP-NOW radio.

While no overlay covers the application, each frame goes straight from the emulator canvas to the panel in internal-RAM strips on a fixed 16.7 ms grid; the sphere upscale and texture blend run on both cores. Conf Buddy measured an even 30 fps on the device (about 28 ms per frame). Every 10 seconds the serial log prints `fps`, frame time, emulator time and panel time; compare these lines on the device before and after rendering changes.
