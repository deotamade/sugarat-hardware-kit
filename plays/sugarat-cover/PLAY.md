# Sugarat Cover · 0.2.5

Sugarat community play 31, firmware 202. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

# Sugarat Cover

Keep a favorite photo on your Sugarat round badge, manage your gallery from a phone, or send a photo copy to a nearby friend.

## On the badge

Tap the cover to open Phone upload, Share a photo and the language switch. Swipe left or right to change the selected photo; neighboring photos are preloaded, so the cover follows your finger. Swipe right on a functional page to return. The action menu closes after seven seconds. English is the default; English and Chinese share a saved preference across the badge and phone page.

## Upload from a phone

1. Tap Phone upload and join the Sugarat hotspot shown on the badge in your phone Wi-Fi settings. It is open by default; Use password enables a displayed eight-digit password.
2. Stay connected if the phone reports no internet. Once the QR code appears on the badge, scan it with your phone camera or open http://192.168.4.1 in your phone browser.
3. Choose a photo, drag to position it, adjust zoom or rotation, then upload. The browser exports a 360 × 360 JPEG with a circular preview.
4. When the badge saves the photo, it closes the QR page and shows the new cover. Open Phone upload again to manage your gallery. Use Set as cover for an existing photo. Manage lets you delete other photos after confirming.

The gallery holds up to 32 JPEGs of up to 160 KiB each, subject to available application storage. This application provides no cloud gallery and does not require a router or internet for its local photo features.

## Share with a nearby badge

Install the same version on two compatible badges. On the receiving badge, choose Share a photo > Receive photo. On the sender, choose Send this photo and select the nearby badge. Compare the six-digit pairing code on both screens and confirm on both. Keep both devices nearby until delivery completes. Select Show on the receiver to use the new photo as its cover.

Sharing sends a copy; it does not delete or automatically exchange the original. ESP-NOW carries the photo with P-256 key agreement and AES-GCM application encryption. Both devices must use the same configured radio channel. Phone management and sharing operate separately. If final delivery confirmation is lost, check the receiving gallery before retrying.

## Installation and validation

Install Sugarat Cover through the Sugarat installation flow for the Sugarat round badge. A fully erased application-data partition receives a new file system on first start. The badge reports damaged or foreign file systems and preserves their contents. Uninstalling removes your photos. A fresh gallery starts with the starter photo.


## Credits

Application code is Apache-2.0. The firmware retains the original board platform, LVGL, Watch font/icon and other third-party notices. The initial sunset artwork comes from the repository UI theme lab. Static photos are supported; animation, slideshow playback and cloud management are outside this release.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_cover.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
