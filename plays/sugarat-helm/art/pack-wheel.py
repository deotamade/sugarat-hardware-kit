"""Pack a square RGBA steering wheel for LVGL 8 RGB565 with byte swapping and alpha."""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent
source = Image.open(ROOT / "helm-wheel.png").convert("RGBA")
wheel = source.resize((320, 320), Image.Resampling.LANCZOS)
pixels = bytearray()
for r, g, b, a in wheel.getdata():
    rgb565 = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
    pixels.extend((rgb565 >> 8, rgb565 & 255, a))
(ROOT.parent / "main" / "helm-wheel.bin").write_bytes(pixels)
