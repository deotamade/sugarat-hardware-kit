#!/bin/sh
set -eu
cd "$(dirname "$0")"
app="$PWD/../../../.thinkready/star-drop/Star Drop.app/Contents"
mkdir -p "$app/MacOS"
cc -std=c11 -O2 -Wall -Wextra -Werror -Imain desktop.c main/game.c main/render.c main/sound.c $(sdl2-config --cflags --libs) -o "$app/MacOS/StarDrop"
cat > "$app/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>StarDrop</string>
<key>CFBundleIdentifier</key><string>ai.sugarat.stardrop</string>
<key>CFBundleName</key><string>Star Drop</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy STAR_DROP_SMOKE=1 "$app/MacOS/StarDrop"
