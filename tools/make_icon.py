#!/usr/bin/env python3
"""Makes the icons: windows/icon.ico for the Windows program, web/favicon.ico and web/apple-touch-icon.png for the web page.

    pip install cairosvg pillow && python3 tools/make_icon.py

Small sizes show web/icon.svg, a plain shield after the coat of arms of Vila Verde, because the arms themselves would be a blur;
large ones show the arms (data/arms.png). Browsers that read SVG get web/icon.svg itself."""
import io
import struct
from pathlib import Path

import cairosvg
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SHIELD = (ROOT / "web/icon.svg").read_bytes()
ARMS = Image.open(ROOT / "data/arms.png").convert("RGBA")


def draw(n):
    if n < 100:
        return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=SHIELD, output_width=n, output_height=n))).convert("RGBA")
    return arms(n, n)


def arms(n, tall):
    """The coat of arms, `tall` dots high, in the middle of a clear square of n dots."""
    small = ARMS.convert("RGBa").resize((round(tall * ARMS.width / ARMS.height), tall), Image.LANCZOS).convert("RGBA")
    square = Image.new("RGBA", (n, n))
    square.paste(small, ((n - small.width) // 2, (n - tall) // 2))
    return square


def png(n):
    b = io.BytesIO()
    draw(n).save(b, "PNG", optimize=True)
    return b.getvalue()


def bitmap(n):  # the older form, which every part of Windows reads
    dots = draw(n).transpose(Image.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA")
    mask = b"\0" * ((n + 31) // 32 * 4 * n)
    return struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, len(dots) + len(mask), 0, 0, 0, 0) + dots + mask


def write(name, sizes):
    images = [png(n) if n == 256 else bitmap(n) for n in sizes]
    out = struct.pack("<HHH", 0, 1, len(sizes))
    at = 6 + 16 * len(sizes)
    for n, i in zip(sizes, images):
        out += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(i), at)
        at += len(i)
    (ROOT / name).write_bytes(out + b"".join(images))
    print(name, at, "bytes")


write("windows/icon.ico", [16, 20, 24, 32, 40, 48, 64, 256])
write("web/favicon.ico", [16, 32, 48])
touch = Image.new("RGBA", (180, 180), (239, 230, 210, 255))  # iPhones and iPads want no clear dots
touch.alpha_composite(arms(180, 158))
touch.convert("RGB").save(ROOT / "web/apple-touch-icon.png", optimize=True)
print("web/apple-touch-icon.png", (ROOT / "web/apple-touch-icon.png").stat().st_size, "bytes")
