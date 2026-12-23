# Sugarat Social Card

A pocket social card for your round Sugarat badge. Show your name, role, company, contact and personal link; edit from a phone and exchange cards with another badge. English by default, with Chinese available.

Community play: Sugarat 玩法社区 #33 (`sugarat_card`), published version 0.1.8.
Source version in this directory: 0.1.8.

## About the play

## Create your card

Tap Set up via QR or the QR icon in the drawer. Scan the first code to join the Sugarat hotspot. Stay connected if your phone reports no internet. The hotspot is open by default. Tap Use password for a private session. Scan the next code or open http://192.168.4.1 in your browser. Enter a name and save.

## Share offline

Swipe right from the left edge to return home. Tap My card QR to show a vCard with your saved details. Recipients can scan it without joining Wi-Fi. Your phone controls the contact preview. Only enter details you want to share. Cards are stored locally in plaintext.

## More controls

Swipe up for Edit, Contacts, Exchange and language settings. To exchange cards, select each other on two badges, compare the six-digit code and confirm on both. Contacts holds twelve identities. English and Chinese are available.

Swipe down from the top and tap Exit to return to your launcher. V3 keeps the selected A/B slot. Legacy launchers use the factory partition.

## Requirements

Sugarat ESP32-S3 round badge with a 360x360 touch screen, 32 MB Flash and 8 MB PSRAM. Installation needs sufficient contiguous application space. Phone editing needs a Wi-Fi-capable phone and browser; badge exchange needs a second badge running Sugarat Social Card. No cloud account is required.

## Make your own (做同款)

1. Download the attachment `sugarat-card.tar.gz` of release `v0.3.19`: https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.19/sugarat-card.tar.gz. It is this folder plus every shared component it uses, including LVGL; nothing else needs to be downloaded. From a repository checkout, `python3 scripts/kit.py export-play --id sugarat-card --directory <new-folder>` writes the same project.
2. Make the requested changes in that standalone project. Keep the components, partition table and license files; do not start from the basic template instead.
3. Raise the version in `version.txt` (and `PROJECT_VER` when CMakeLists.txt sets it).
4. Build with ESP-IDF 5.5.4 for `esp32s3`. The application image is `build/sugarat_card.bin`; it is the only file to install.
5. Install the application image through the Sugarat desktop app or a launcher slot. Never change the device partition table or reuse a historical flash address.

Report compilation, desktop preview, written-byte verification, startup and physical behavior separately.
