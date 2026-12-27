# Sugarat Voice Recorder · 0.1.7

Sugarat community play 38, firmware 198. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Tap the microphone to record. Hold the stop button for 1.2 seconds to save, or let the recorder stop automatically at 90 seconds. The saving screen shows the clip duration and an animated waveform. Wait for **Recording saved** before powering off.

Swipe up and open **Recordings** to play or manage your clips. Press and hold a recording to delete it after confirmation. New recordings are stored locally as mono WAV files.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_recorder.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
