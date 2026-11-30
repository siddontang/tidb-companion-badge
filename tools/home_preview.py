"""Turn raw home frames (tools/home_preview.c) into a round 360 px GIF like the badge screen."""
import struct
import sys
from PIL import Image, ImageDraw, ImageFont

raw, out = sys.argv[1], sys.argv[2]
EDGE, NAVY = 278, (16, 28, 48)
data = open(raw, 'rb').read()
size = EDGE * EDGE * 2
round_mask = Image.new('L', (360, 360), 0)
ImageDraw.Draw(round_mask).ellipse((0, 0, 359, 359), fill=255)
try:
    font = ImageFont.truetype('/System/Library/Fonts/Supplemental/Arial.ttf', 18)
except OSError:
    font = ImageFont.load_default()
frames = []
for i in range(len(data) // size):
    chunk = data[i * size:(i + 1) * size]
    pixels = []
    for (v,) in struct.iter_unpack('>H', chunk):
        pixels.append(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
    art = Image.new('RGB', (EDGE, EDGE)); art.putdata(pixels)
    screen = Image.new('RGB', (360, 360), NAVY)
    screen.paste(art, (41, 9))
    ImageDraw.Draw(screen).text((180, 309), 'Tap to meet TiDB', fill=(133, 230, 201), font=font, anchor='mm')
    disc = Image.new('RGB', (360, 360), (0, 0, 0)); disc.paste(screen, mask=round_mask)
    frames.append(disc)
frames[0].save(out, save_all=True, append_images=frames[1:], duration=50, loop=0)
