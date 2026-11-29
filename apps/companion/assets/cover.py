"""Build the launcher cover (Tia bust in a mint ring) as an ALCOVER1 blob.

Usage: python assets/cover.py [out.bin] [--png preview.png]

Format the device launcher expects (verified on hardware 2026-11-29):
64-byte header '<8sBBHHHII40s' = magic, ver 1, fmt 1, width, height, 0,
payload length, crc32(payload), app id; payload = RGB565 LITTLE-endian
plane + A8 plane; whole blob padded with 0xFF to 0xE000 (56 KiB).
"""
import struct, sys, zlib
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
E = 132                      # cover edge in pixels
SLOT = 0xE000                # cover region size on flash
APP_ID = b"tidb.companion"   # must match main/descriptor.c


def render():
    master = Image.open(ROOT / "assets/tia-master.png").convert("RGBA")
    S = E * 4
    bg = Image.new("RGBA", (S, S), (0x10, 0x1C, 0x30, 255))
    d = ImageDraw.Draw(bg)
    d.ellipse((0, 0, S - 1, S - 1), fill=(0x85, 0xE6, 0xC9, 255))
    d.ellipse((14, 14, S - 15, S - 15), fill=(0x1C, 0x2E, 0x4C, 255))
    bust = master.crop((180, 20, 1080, 920)).resize((S - 28, S - 28), Image.Resampling.LANCZOS)
    inner = Image.new("L", (S, S), 0)
    ImageDraw.Draw(inner).ellipse((14, 14, S - 15, S - 15), fill=255)
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    layer.alpha_composite(bust, (14, 30))
    bg.paste(layer, (0, 0), Image.composite(layer.getchannel("A"), Image.new("L", (S, S), 0), inner))
    small = bg.resize((E, E), Image.Resampling.LANCZOS)
    disc = Image.new("L", (S, S), 0)
    ImageDraw.Draw(disc).ellipse((0, 0, S - 1, S - 1), fill=255)
    out = Image.new("RGBA", (E, E), (0, 0, 0, 0))
    out.paste(small, (0, 0), disc.resize((E, E), Image.Resampling.LANCZOS))
    return out


def encode(img):
    rgb, alpha = bytearray(), bytearray()
    for r, g, b, a in img.get_flattened_data():
        rgb += struct.pack("<H", (r >> 3) << 11 | (g >> 2) << 5 | b >> 3)
        alpha.append(a)
    data = bytes(rgb + alpha)
    hdr = struct.pack("<8sBBHHHII40s", b"ALCOVER1", 1, 1, E, E, 0, len(data), zlib.crc32(data), APP_ID)
    blob = hdr + data
    assert len(blob) <= SLOT
    return blob.ljust(SLOT, b"\xff")


if __name__ == "__main__":
    args = sys.argv[1:]
    png = None
    if "--png" in args:
        i = args.index("--png"); png = args[i + 1]; del args[i:i + 2]
    out = Path(args[0]) if args else ROOT / "build/launcher-cover.bin"
    img = render()
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(encode(img))
    if png:
        img.save(png)
    print(out)
