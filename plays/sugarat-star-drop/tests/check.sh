#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out="$PWD/../../../.thinkready/star-drop"
mkdir -p "$out"
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g -Imain main/game.c main/render.c main/sound.c tests/test.c -o "$out/check"
cd "$out"
./check
python3 - <<'PY'
from PIL import Image
import wave
from pathlib import Path
with wave.open('sounds.wav','wb') as out:
    out.setparams((1,2,16000,0,'NONE','NONE'))
    out.writeframes(Path('sounds.pcm').read_bytes())
for name in ['ready','play']:
    image = Image.open(name+'.ppm').convert('RGBA')
    for y in range(360):
        for x in range(360):
            if image.getpixel((x,y))[:3] == (0,0,0):
                image.putpixel((x,y),(0,0,0,0))
    image.save(name+'.png')
PY
