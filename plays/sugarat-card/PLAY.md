# Sugarat Social Card

A pocket social card for your round Sugarat badge. Show your name, role, company, contact and personal link; edit from a phone and exchange cards with another badge. English by default, with Chinese available.

Community play: Sugarat 玩法社区 #33 (`sugarat_card`), published version 0.1.7.
Source version in this directory: 0.1.7.

## About the play

## Your card, on your badge

The Arc edition follows the round screen: your name and page titles use the upper arc, and short instructions use the lower arc. A centered monogram, role, company and contact address use warm black, ivory and terracotta. Names too wide for the arc retain a complete scrolling line. English uses smooth Montserrat fonts; Chinese keeps its existing font coverage. Tap My card QR to share directly, or swipe up for Exchange, Edit, Contacts and language controls. Long fields scroll automatically. The personal link remains in your QR data and received-card details. Swipe right from the left edge to return.

## Edit from your phone

Open Edit, join the displayed Sugarat Wi-Fi hotspot and stay connected if your phone reports no internet. After connecting, scan the editor-page QR or open http://192.168.4.1. Wi-Fi sign-in windows show a browser guide explaining their restricted features and permissions. Copy the address, close that window while keeping Wi-Fi connected, then open the address in Safari, Chrome or another browser. If copying is unavailable, enter the address manually. Save reports success only after the badge confirms persistence. No account or mobile app is required. A temporary hotspot password is optional.

## Share offline

Your card QR contains contact data directly. Recipients do not need to join your hotspot or open a website. Version 0.1.7 includes both the display name and structured name to improve contact-reader compatibility. The phone or scanner controls its contact preview layout and portrait; iPhone name display still needs physical-device acceptance.

For badge-to-badge exchange, open Exchange on both badges, select the other badge, compare the six-digit code and confirm on both screens. Encrypted ESP-NOW transfer acknowledges a card after local saving. Contacts holds twelve identities; another exchange with the same identity updates its entry.

## English by default

Fresh installations start in English. Chinese remains available from the drawer. Existing language preferences and saved card fields are retained. The cover is an example profile rendered by the actual application UI.

## Validation and current limits

First-use storage initialization checks every usable wear-levelled byte before creating a filesystem. Existing contents and read or cleanup failures block initialization; no fallback formatting is attempted for populated storage.

Version 0.1.7 fits within 2.5 MiB. Host checks cover storage, simulated encrypted exchange, pointer gestures, browser editing and QR decoding. Firmware compilation and repository build checks pass. These checks do not establish real iPhone contact rendering, physical touch or radio behavior; device testing is pending. Card fields are public and stored locally in plaintext. Only enter details you want to share.

## Requirements

Sugarat ESP32-S3 round badge with a 360x360 touch screen, 32 MB Flash and 8 MB PSRAM. Installation needs sufficient contiguous application space. Phone editing needs a Wi-Fi-capable phone and browser; badge exchange needs a second badge running Sugarat Social Card. No cloud account is required.

## Make your own (做同款)

1. Download the attachment `sugarat-card.tar.gz` of release `v0.3.13`: https://github.com/suoyousheng-bot/sugarat-hardware-kit/releases/download/v0.3.13/sugarat-card.tar.gz. It is this folder plus every shared component it uses, including LVGL; nothing else needs to be downloaded. From a repository checkout, `python3 scripts/kit.py export-play --id sugarat-card --directory <new-folder>` writes the same project.
2. Make the requested changes in that standalone project. Keep the components, partition table and license files; do not start from the basic template instead.
3. Raise the version in `version.txt` (and `PROJECT_VER` when CMakeLists.txt sets it).
4. Build with ESP-IDF 5.5.4 for `esp32s3`. The application image is `build/sugarat_card.bin`; it is the only file to install.
5. Install the application image through the Sugarat desktop app or a launcher slot. Never change the device partition table or reuse a historical flash address.

Report compilation, desktop preview, written-byte verification, startup and physical behavior separately.
