# Squad Talk · 0.2.1

Sugarat community play 29, firmware 197. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

Squad Talk

Same channel. Hold to talk.

Start a nearby push-to-talk group with Sugarat round badges. Choose the same channel, wait for GROUP ONLINE, hold the large fingerprint button to speak, then release to listen. ESP-NOW carries voice directly between the badges without a router, phone, account or server.

## How to play

1. Install Squad Talk 0.2.1 on every badge in the group and turn them on.
2. Swipe left on the screen background for the next channel, or right for the previous channel. CH 01 to CH 08 wrap around. Start outside the fingerprint button and below the top control strip. Each boot starts on CH 01.
3. Wait for READY TO ROLL and GROUP ONLINE.
4. Hold HOLD TO TALK. YOU ARE ON AIR confirms transmission; release when finished.
5. Other badges on the same channel show SOMEONE TALKING and LISTENING while playing your voice. Take turns to reply.

The cream, lavender and lime interface has a bottom half-ellipse fingerprint touch target, clear speaking/listening states and audio activity bars. A swipe changes one channel on release. Taps, short drags and predominantly vertical drags do not change channels. A drag starting on the speech button cancels speech when it leaves the button and does not change channels. The fingerprint is a touch illustration, not a biometric reader. Swipe down from the top for the platform controls.

## Conversation behavior

One person speaks at a time. Each turn is limited to 30 seconds. Releasing or moving off the button, opening platform controls, or screen suspension cancels transmission; resuming requires a new press. Badges can join a channel while someone is speaking. Channels share the same 2.4 GHz radio channel and do not encrypt voice. Range has not been measured.

## Installation and verification

Version 0.2.1 uses the group voice protocol. Update every badge in the group to 0.2.1. Physical group size, audio quality and range are pending device tests.

## Credits

Application code: Apache-2.0. Includes the upstream platform foundation, Nunito glyph subsets under SIL OFL 1.1, and the retained MIT notice for the atomic14 ESP32 walkie-talkie reference. No audio recordings or Wi-Fi credentials are stored by this application.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/squad_talk.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
