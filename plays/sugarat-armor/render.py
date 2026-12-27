"""Generate the native LVGL 8-bit indexed pairing screen and its desktop preview."""
import json
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
URL = 'https://sugarat-armor-fly.vercel.app/'
S = 4
cyan, ice, gold = '#24eaff', '#dbfbff', '#ffcc69'
screen = Image.new('RGB', (360*S, 360*S), '#030c16')
draw = ImageDraw.Draw(screen)


def line(points, color, width=1):
    draw.line([(x*S, y*S) for x, y in points], color, round(width*S), joint='curve')


def arc(radius, start, stop, width, color):
    a, b = (180-radius)*S, (180+radius)*S
    draw.arc((a, a, b, b), start, stop, color, round(width*S))


def label(y, value, face, size, color):
    font = ImageFont.truetype('/System/Library/Fonts/Supplemental/' + face + '.ttf', size*S)
    draw.text((180*S, y*S), value, color, font=font, anchor='mm')


for side in (0, 180):
    for sign in (-1, 1):
        def segment(r, start, end, width, color):
            a, b = sorted([side+start*sign, side+end*sign])
            arc(r, a, b, width, color)
        segment(176, 0, 79, 1, '#296079')
        segment(173, 6, 76, 5, '#123447')
        for start, end in [(8, 24), (26, 42), (46, 65)]:
            segment(172, start, end, 3, cyan)
        segment(173, 68, 77, 6, '#cb392b')
        segment(165, 66, 78, 1, gold)
        segment(160, 2, 34, 1, '#42a5bf')
        segment(152, 4, 28, 2, '#145971')
        for angle in range(0, 30, 3):
            segment(144, angle, angle+0.55, 7 if angle%9 == 0 else 3, cyan)
    arc(174, side-5, side+5, 8, '#b22a21')
    arc(163, side-4, side+4, 2, gold)

line([(168, 22), (180, 10), (192, 22)], cyan, 4)
label(41, 'ARMOR FLY', 'Arial Bold Italic', 25, ice)
label(65, 'M O T I O N   C O N T R O L L E R', 'Arial Narrow Bold', 14, gold)
for x in (-1, 1):
    for y in (-1, 1):
        line([(180+x*a, 163+y*b) for a, b in [(57, 79), (72, 79), (79, 72), (79, 57)]], cyan, 2)
    for r, start, end, w, c in [(119, -31, 31, 2, '#27758b'), (114, -24, 24, 4, cyan),
                                (108, -8, 8, 2, gold)]:
        center = 0 if x == 1 else 180
        arc(r, center+start, center+end, w, c)
label(259, 'Open on computer', 'Arial Bold', 16, cyan)
label(281, URL.split('/')[2], 'Arial Narrow Bold', 18, '#ffffff')
line([(134, 307), (145, 318), (140, 323), (140, 303), (145, 308), (134, 319)], cyan, 2)
label(313, 'Waiting', 'Arial Bold', 16, ice)
draw.ellipse((219*S, 310*S, 225*S, 316*S), fill=gold)
for i in range(3):
    arc(170-i*5, 83+i, 97-i, 2, cyan if i == 0 else '#287a9b')

screen = screen.resize((360, 360), Image.Resampling.LANCZOS)
matrix = json.loads(subprocess.check_output(['node', '-e', """
const qr = require('./node_modules/.pnpm/node_modules/qrcode-generator')(0, 'M');
qr.addData(process.argv[1]);
qr.make();
const indices = Array.from({length: qr.getModuleCount()}, (_, i) => i);
console.log(JSON.stringify(indices.map(y => indices.map(x => qr.isDark(y, x)))));
""", URL], cwd=ROOT.parents[2]))
assert len(matrix) == 29
draw = ImageDraw.Draw(screen)
draw.rectangle((106, 89, 253, 236), 'white')
for y, row in enumerate(matrix):
    for x, dark in enumerate(row):
        if dark:
            a, b = 122+x*4, 105+y*4
            draw.rectangle((a, b, a+3, b+3), 'black')

indexed = screen.quantize(256)
palette = indexed.getpalette()
# LVGL 8 reads an array of lv_color32_t (BGRA) before the pixel indices.
colors = b''.join(bytes([b, g, r, 255]) for r, g, b in zip(*[iter(palette)]*3))
assert len(colors) == 1024
(ROOT/'main/pairing.idx').write_bytes(colors + indexed.tobytes())
mask = Image.new('L', (360, 360))
ImageDraw.Draw(mask).ellipse((0, 0, 359, 359), fill=255)
preview = indexed.convert('RGB')
preview.putalpha(mask)
preview.save(ROOT/'pairing.png')
