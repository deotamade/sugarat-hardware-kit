# Open Water for Sugarat

Open Water runs on a computer. The Sugarat round badge is the motion controller. Install Sugarat Helm from the Open Water details in Sugarat’s Play community, open the game from the same details, then select **Connect Controller** and choose **Sugarat Helm**. Tilt forward to accelerate, tilt back to reverse, and rotate left or right to steer. The badge shows the wheel after the first throttle input. The game also supports keyboard controls.

## Build and preview

Run `idf.py build` with ESP-IDF 5.5.4 in this directory. The application image is `build/sugarat_helm.bin`. It uses the Sugarat 0.2.1 round-badge template, Watch controls, and QMI8658 IMU component. Run `python art/pack-wheel.py` with Pillow to rebuild the embedded RGB565 asset from `art/helm-wheel.png`.

Apply `open-water-helm.patch` to [Open Water](https://github.com/bob6664569/open-water) at `285b6ce`. From the Open Water directory, run `python3 -m http.server --bind 127.0.0.1 --directory site 8930`. Open <http://127.0.0.1:8930/?quality=low> in desktop Chrome. For existing local USB development only, add `&setup=usb`. That mode requires the built image at `site/assets/sugarat/sugarat_helm.bin` and a matching version, size, and SHA-256 in `firmware.json`. The published game uses community installation.

## Community release draft

**Title** Open Water

**Summary** Sail a 3D ocean using your Sugarat badge as a motion controller.

**About** Install Sugarat Helm from this play, then select Open game. In the game, select Connect Controller and choose Sugarat Helm. Tilt the badge forward to accelerate, tilt it back to reverse, and rotate it to steer. You can also play with the keyboard.

**Requirements** A Sugarat ESP32-S3 round badge with a 360×360 display and 32 MiB of flash, plus a desktop browser with Web Bluetooth for motion controls. The keyboard mode works without a badge.

**Release notes** English controller screens and game controls. The badge explains where to open the game and connect.

Host the English game at its final HTTPS address. On the official product, set `extra_info.play.web_game` to an object with the deployed `url` and `controller: "sugarat_helm"`. Upload the application image as a firmware version of the same product. Use the wheel artwork as the cover. Complete the community-install and browser Bluetooth checks before publishing device-test claims.

## Controller protocol

The service UUID is `735a2001-6dc2-4144-8a01-dc38c5469120`. The control characteristic UUID is `735a2002-6dc2-4144-8a01-dc38c5469120`. Notifications are 12 bytes and sent about every 33 ms. Byte 0 is protocol version 4. Byte 1 uses bit 0 for valid motion data, bit 1 for a start request, and bit 3 for a paused badge. Bytes 2–3 are the little-endian sequence. Bytes 4–5 and 6–7 are signed rudder and throttle values divided by 1000. Bytes 8–9 and 10–11 are signed roll and pitch values in hundredths of a degree. The browser applies roll and pitch to its badge model.

Hold the badge upright with the screen facing you for the fixed neutral orientation. Pitch within 5° is neutral. From 5° to 25° the thrust increases linearly, then stays at its maximum of 100% forward or 45% in reverse. Roll within 4° is neutral, and roll of 35° or more applies full rudder. Disconnecting, hiding the game, or losing valid signals for 500 ms returns the controls to neutral.

Run `npm test` in Open Water for BLE decoding, input timeout, and local development installer checks. Firmware compilation, community installation, Bluetooth, and handheld response are separate checks.
