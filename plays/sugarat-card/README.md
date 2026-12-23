---
description: "Display and exchange a five-field social card on the SDGOODS round badge, edit it from a phone, and build the application without flashing."
---

# Sugarat Social Card

English | [中文](README.zh.md)

## Summary

Display company, nickname, role, one contact and a personal URL on the 360×360 SDGOODS ESP32-S3 badge. Swipe up for vCard QR, device exchange, phone editing, received cards and language selection. [Validation](validation.json) separates native checks, firmware compilation and physical-device acceptance.

## Contents

- [Controls](#controls)
- [Phone editing](#phone-editing)
- [Device exchange](#device-exchange)
- [Saving](#saving)
- [Build and checks](#build-and-checks)
- [Limits and sources](#limits-and-sources)

<a id="controls"></a>
## Controls

The home screen uses the launcher’s warm black, ivory and terracotta palette. The 28 px name follows the upper circular inset, with a centered monogram, role/company and contact address below it. Page titles use the upper arc and short instructions use the lower arc. Names too wide for the arc retain a full scrolling line beneath a My card heading. English uses the built-in Montserrat fonts; Chinese uses the existing Watch fonts and CJK fallback. The 200×44 px My card QR button opens offline sharing directly; the personal URL remains available in received-card details and the QR data. Long fields scroll horizontally. Start in the lower screen and swipe up to reveal the drawer; it follows the finger and snaps into place. Its four 96×64 px icon buttons have 24 px horizontal and 8 px vertical gaps; a 104×40 px language control sits below them. All five targets fit the round screen. The background stays visible at its original brightness. Swipe down or tap outside to dismiss. Sliding across an icon does not activate it. Subpages return with a rightward swipe beginning at the left edge; there is no Back button. Received cards support bounded horizontal swipes from the interior. The BSP retains top-down system controls, pause/resume, launcher exit and power-latch handling.

The card QR contains vCard 3.0 data, so recipients can save a contact without joining the hotspot or opening a website. FN preserves the display name; N retains the entire name in its given-name component without guessing family-name order. TITLE carries the role and ORG the company. The scanner owns the contact preview layout, spacing and default portrait; the device monogram is not an embedded contact photo.

The device starts in English when no preference exists. Existing language preferences remain in effect. The drawer language control switches Chinese and English after committing and reading back the independent NVS setting; it does not change the card record format. An unconfirmed setting reports a visible error and keeps the displayed language.

<a id="phone-editing"></a>
## Phone editing

On first use, tap Set up via QR or the drawer QR icon. Scan the Wi-Fi code to join the Sugarat hotspot or select it manually. After saving, swipe right from the left edge and tap My card QR for the offline contact code. To change your card later, open Edit from the drawer. Swipe down from the top and tap Exit to return to a recognized launcher. V3 keeps the selected A/B slot and rollback records. Older launchers use the factory partition.

The hotspot opens without a password by default. Use password restarts the hotspot with a fresh eight-digit WPA2 password; Remove password restores the open hotspot. Keep the connection when the phone reports no internet. After a phone joins, the badge automatically displays the editor-page QR; disconnecting returns to the connection step.

Captive DNS, HTTP probe redirects and DHCP option 114 offer automatic page entry on supported phones; the operating system controls whether a window opens. Recognized iOS and Android sign-in web views show a browser guide explaining their restricted features and permissions. Copy the address, close the window while keeping the badge Wi-Fi connected, and enter it in Safari, Chrome or another phone browser. If copying is unavailable, type `http://192.168.4.1` manually. The page does not attempt to launch Safari. Otherwise scan the page QR with the phone camera or enter that address in a browser. The root address redirects into the current editing session; profile APIs still require its token. Fill the fields and save; success appears only after the device commits and reads back the record. No account, cloud or mobile app is required. Left-edge return, platform controls, power-off and the default five-minute timeout close the hotspot. Reopening creates a new authorization. Editing and ESP-NOW run in separate sessions.

Text limits are UTF-8 bytes: nickname 48, company 64, role 64, contact 96 and URL 160. Nickname is required. Contact type is Email, Phone or WeChat; URLs use HTTP or HTTPS. The device validates text and rejects unsupported glyphs. Long fields scroll on the badge and use an ellipsis in the phone preview; QR and exchange retain the complete fields. The phone preview shows content rather than a calibrated device simulation. Every field is public card data. The editor opens in the device language and offers an independent language switch; its URL retains that choice across refreshes. Switching language preserves form contents and translates validation, authorization and save failures.

<a id="device-exchange"></a>
## Device exchange

Both badges open Exchange, discover each other and explicitly select the peer. They display a shared six-digit code; each user compares it on both screens and confirms. Ephemeral P-256 agreement derives separate AES-GCM direction keys. Profiles transfer only after both authenticated confirmations. Bounded fragments retry within a finite window, reject replay and deduplicate receipt. A card is acknowledged only after verified local saving. Success requires both local receipt and the peer's acknowledgement; a timeout after local saving reports that the remote outcome is unconfirmed. Discovery broadcasts nickname and ephemeral pairing data; profile contact fields remain inside encrypted transfer. This protocol interoperates with this application.

<a id="saving"></a>
## Saving

The app uses its own `sugarat_card` identity and data directory. Existing private NVS records stay authoritative. Otherwise, mounted appdata holds two sequence-numbered, SHA-256-checked files; missing appdata partitions permit private NVS fallback. Damaged or unavailable filesystems, invalid records, unknown versions and unconfirmed writes stop mutations and preserve records for recovery. When FAT mounting fails, the app checks every usable byte through the wear-levelling API, including the end of the logical volume. Only a fully erased logical volume receives its first filesystem. A read or handle-cleanup failure prevents initialization. Existing filesystem contents and shared NVS are never erased or reformatted. NVS writes retain a free-entry reserve and may refuse when shared storage is insufficient. Stored fields are plaintext. There are twelve received-card slots; another transfer from a known identity updates that entry, while a new identity is refused at capacity. No contact is automatically evicted.

<a id="build-and-checks"></a>
## Build and checks

Activate ESP-IDF 5.5.4 for ESP32-S3, then run from the repository root:

```sh
idf.py -C plays/sugarat-card -B /tmp/sugarat-card-build build
```

The application image is `/tmp/sugarat-card-build/sugarat_card.bin`. The build rejects an image larger than 2.5 MiB. Platform partitions remain the initialized template. Device layout and available launcher capacity require inspection before a later installation; building does not authorize or perform a write.

With `IDF_PATH` set to the SDK checkout, CMake, Ninja, OpenSSL 3, zlib, Python and Pillow installed, run:

```sh
python3 plays/sugarat-card/tools/check_host.py --output /tmp/sugarat-card-checks
```

Each run owns a new output directory containing the native build, sanitizer results, bilingual text snapshot, actual LVGL images and `drawer-swipe.gif`. The browser editor check additionally needs the repository's Playwright installation and Chromium; pass that run's `build` directory to `tools/check_editor.py --build <build-directory> --output <review-directory>`. It uses a private loopback server and the actual C parser/file store to check both languages, refreshes, narrow layouts and unconfirmed saves. Native checks also exercise the real language persistence implementation with an NVS adapter and injected write failures. Native HTTP checks execute the firmware handlers for root/probe redirects, captive JSON, API authorization and queued/save-failure responses. Neither check emulates the ESP-IDF Wi-Fi driver.

`tools/prepare_assets.py --check` checks the embedded editor. To regenerate it, run the script without that flag; `--font-dir <lvgl>/scripts/built_in_font` additionally regenerates fonts from the retained Source Han Sans inputs. Font sources are supplied, so a normal firmware build needs no font generator.

<a id="limits-and-sources"></a>
## Limits and sources

The application uses the Sugarat SDGOODS kit 0.2.1, its BSP, LVGL 8.3.11 and Watch controls. English uses four-bit Montserrat at 14, 16, 20 and 28 px. The Watch 16 px and 28 px fonts retain two-bit anti-aliased common Chinese glyphs. The rest of the basic CJK block uses one shared compressed 16 px monochrome font, scaled for titles. Emoji are unsupported. BSP, application, LVGL, fonts and icon designs retain their included licenses and notices. Fri3d Friends informs the interaction direction; no code from that project or GPL badge projects is imported. [Hardware reference](../../references/hardware.md) identifies the documented board.

The firmware does not implement NFC, avatar uploads, interest matching, vCard file import, contact deletion or cloud synchronization. Battery use, physical frame rate, phone-to-hotspot behavior, QR scanning, two-device radio range and launcher coexistence require hardware acceptance. [Source entry](main/apps/ui_helloapp.c) owns runtime integration; [the UI](main/card/card_view.c), [exchange](main/card/card_exchange.c), [network](main/card/card_network.c) and [store](main/card/card_store.c) own their respective behavior. No serial access or device write is part of the supplied checks.
