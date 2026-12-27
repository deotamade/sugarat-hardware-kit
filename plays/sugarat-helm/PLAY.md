# Open Water · 1.4.2

Sugarat community play 47, firmware 205. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Open Water runs on your computer. In this play’s details, select **Install on device** to install Sugarat Helm, then select **Open game**. In the game, select **Connect Controller** and choose **Sugarat Helm**. Tilt the badge forward to accelerate, tilt it back to reverse, and rotate it to steer. You can also play with the keyboard.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_helm.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
