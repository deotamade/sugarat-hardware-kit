# Hamster Wheel · 1.0.1

Sugarat community play 44, firmware 191. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Turn the badge gently to help your hamster run in its wooden wheel. Change direction and it hops to turn around. Keep spinning too fast and it tumbles, then asks you to slow down. Soft wooden footsteps and short sounds follow the action. This play runs offline.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_hamster.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
