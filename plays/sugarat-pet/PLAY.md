# Pocket Companion · 0.2.3

Sugarat community play 27, firmware 193. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

# Pocket Companion

Raise Ember, a pixel companion, on the round touch screen.

## How to play

- **Tap Ember**: pet it
- **Feed**: feed it; it refuses when it is full
- **Play**: play together; uses energy and lifts its mood
- **Sleep / Wake up**: switch to the night scene to sleep; Ember wakes up on its own once rested
- **Stats**: view the five stats (hunger, mood, energy, cleanliness, health) and the current level
- **Clean**: clean up droppings

## Growth

Ember grows only while you keep it company in the foreground; each level takes 30 minutes. Levels 1–10 are Baby, 11–30 Growing, and 31–50 Adult. Growth pauses while you are away from the app or the control center is open, so Ember never starves while the device is off. Neglect lowers health to a recoverable floor of 20; this version has no death.

## Saving

Progress is stored in a dedicated NVS save with two checksummed records. It saves automatically after actions, and also before returning to the launcher and before power-off. A sudden power loss may lose progress made since the last successful save.

Fully offline with an English UI. The care logic is based on the MIT-licensed epet; Ember is an original pixel character.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_pet.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
