# Magic Bottle · 0.2.2

Sugarat community play 26, firmware 194. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

# Magic Bottle

Turn the Sugarat round screen into a motion-controlled magic bottle. Play alone or share liquid with a friend's Sugarat device without a router or internet.

- Tilt and shake to move the liquid; tap for four color themes and hold to reset in Solo.
- Swipe right for a full-screen menu with large buttons; set Fill, or leave a bottle empty to catch a friend's liquid. The arc on the right rim shows how full the bottle is.
- Host a room, join from the other device and accept the invitation. The top edge is the bottle mouth: keep the receiver upright, tip the sender mouth downward, then exchange postures to pour back. Arrows at the mouth show who is catching.
- The stream drains from one bottle and splashes into the other in the sender's color, then blends gradually; shaking mixes faster. Full bottles and empty sources stop transferring.
- Only the theme is saved. New solo bottle starts a fresh practice bottle; exiting or restarting ends session liquid.
- English interface; silent.

See [play instructions and limits](README.md#play). The simulation derives from MIT-licensed FluidBox; Sugarat maintains the circular container, rendering, liquid accounting and device integration.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_fluid.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
