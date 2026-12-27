# Armor Fly · 0.1.14

Sugarat community play 49, firmware 186. Start in [`main/ui_helloapp.c`](main/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Launch Armor Fly on your Sugarat badge. Scan the QR code for the game link or open [Armor Fly](https://sugarat-armor-fly.vercel.app/) in desktop Chrome or Edge. On the computer, select **Connect Sugarat** and choose **Sugarat Armor**.

Hold the badge flat, screen up, with the arrow pointing toward the computer. Tilt left or right to turn. Lift the arrow edge to climb or lower it to descend. Tap the reactor core to switch views. The game also supports keyboard play.

Short-press the physical button on the controller screen or choose **Exit** in Control Center to return to the launcher.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_armor.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
