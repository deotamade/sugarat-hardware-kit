# Round Race · 0.2.2

Sugarat community play 30, firmware 188. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

# Round Race

Two tilt-controlled games for the Sugarat round screen: a three-lap kart race and a marble maze. Play alone or race a friend's badge nearby without a router or internet.

- **Tilt Racer**: tilt left or right to steer while the car accelerates by itself. Three laps on Coast Cruise, Red Canyon or Neon Loop. In Solo you start behind three computer rivals; hit the orange chevron boost pads and pass them, but leaving the road or touching a rival costs speed.
- **Marble Run**: tilt in any direction to roll a marble through Jade Garden, Amber Ruins or Ice Corridor. The ball rolls with gravity and bounces off walls; collect three gold checkpoints, then reach the checkered finish.
- **Any hold works**: lie the badge flat, hold it upright or anywhere between, and tap Start here; that posture becomes level.
- **Versus**: both badges pick the same mode and map, tap Versus and Ready. The first badge across the line wins; the other ends at once with Defeat - 2nd and the winner's time.
- **Sound**: engine, boost, contact, overtake, lap, rolling marble, wall knocks, checkpoint chimes, countdown and win or defeat tunes, following the control-centre volume.
- English interface. Times are not saved.

To return to the Sugarat launcher, short-press the power key with system overlays closed or swipe down from the top and select **Exit**.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_race.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
