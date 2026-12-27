# Sugarat Social Card · 0.1.8

Sugarat community play 33, firmware 189. Start in [`main/apps/ui_helloapp.c`](main/apps/ui_helloapp.c). Search the application directory first and open only the components it calls. Keep the board and launcher integration intact.

## Create your card

Tap Set up via QR or the QR icon in the drawer. Scan the first code to join the Sugarat hotspot. Stay connected if your phone reports no internet. The hotspot is open by default. Tap Use password for a private session. Scan the next code or open http://192.168.4.1 in your browser. Enter a name and save.

## Share offline

Swipe right from the left edge to return home. Tap My card QR to show a vCard with your saved details. Recipients can scan it without joining Wi-Fi. Your phone controls the contact preview. Only enter details you want to share. Cards are stored locally in plaintext.

## More controls

Swipe up for Edit, Contacts, Exchange and language settings. To exchange cards, select each other on two badges, compare the six-digit code and confirm on both. Contacts holds twelve identities. English and Chinese are available.

Swipe down from the top and tap Exit to return to your launcher. V3 keeps the selected A/B slot. Legacy launchers use the factory partition.

## Build and test

Use the Sugarat desktop build tool once and reuse its build ID in the simulator. For a standalone command-line build use ESP-IDF 5.5.4 for ESP32-S3 and run `idf.py build` from this folder. The application image is `build/sugarat_card.bin`. Verify physical behavior separately. Preserve the original license notices and choose a new version before publishing changes.
