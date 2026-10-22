"""Draws the Guide's Screen Recorder icons (Record, Stop, Stream) in the style
of 1888's own transport icons (hud.xex: mediaPlay.png and the rest), which
has no record, stop or stream picture of its own: 32 x 32, the glyph grey
(#484848, alpha 0xBB) above y 15.5 and black (alpha 0xAA) below, its edges
softened (the user, 2026-10-18: the recorder panel as three icon buttons).
Drawn on the 32 grid, saved at <size> (the Guide panel's: 38, the user's
mockup, 2026-10-20).

    python tools/recorder_icons.py <out dir> [size]   (recRecord.png, recStop.png, recShot.png, recStream.png, recSettings.png)
"""
import math
import os
import sys

from PIL import Image, ImageDraw

SIZE, SS = 32, 8                    # the icon, and how finely its shape is sampled


def shape(draw_fn, size):
    """The glyph's coverage (0-255 per pixel), drawn SS times larger and averaged."""
    big = Image.new("L", (SIZE * SS, SIZE * SS), 0)
    draw_fn(ImageDraw.Draw(big), SS)
    return big.resize((size, size), Image.BOX)


def icon(mask):
    size = mask.size[0]
    out = Image.new("RGBA", (size, size), (255, 255, 255, 0))
    for y in range(size):
        top = y * 2 < size
        grey, alpha = (0x48, 0xBB) if top else (0x00, 0xAA)
        for x in range(size):
            cover = mask.getpixel((x, y))
            if cover:
                out.putpixel((x, y), (grey, grey, grey, alpha * cover // 255))
    return out


def record(d, s):
    d.ellipse((7 * s, 7 * s, 25 * s, 25 * s), fill=255)


def stop(d, s):
    d.rounded_rectangle((8 * s, 8 * s, 24 * s, 24 * s), radius=2 * s, fill=255)


def stream(d, s):
    c = 16 * s
    d.ellipse((c - 3.5 * s, c - 3.5 * s, c + 3.5 * s, c + 3.5 * s), fill=255)
    for r in (8, 12.5):                     # two arcs either side: "((o))"
        w = int(2.8 * s)
        box = (c - r * s, c - r * s, c + r * s, c + r * s)
        d.arc(box, 140, 220, fill=255, width=w)
        d.arc(box, -40, 40, fill=255, width=w)


def settings(d, s):
    """A cog: eight teeth round a ring, its middle open."""
    c = 16 * s
    for k in range(8):
        a = k * math.pi / 4
        tooth = []
        for da, r in ((-0.22, 7.5), (0.22, 7.5), (0.16, 11), (-0.16, 11)):
            tooth.append((c + math.cos(a + da) * r * s, c + math.sin(a + da) * r * s))
        d.polygon(tooth, fill=255)
    d.ellipse((c - 8.5 * s, c - 8.5 * s, c + 8.5 * s, c + 8.5 * s), fill=255)
    d.ellipse((c - 3.5 * s, c - 3.5 * s, c + 3.5 * s, c + 3.5 * s), fill=0)


def shot(d, s):
    """A camera: its body, the viewfinder's bump on top, the lens open."""
    d.rounded_rectangle((5 * s, 11 * s, 27 * s, 25 * s), radius=2.5 * s, fill=255)
    d.rounded_rectangle((11 * s, 7.5 * s, 21 * s, 12 * s), radius=1.5 * s, fill=255)
    c, cy = 16 * s, 18 * s
    d.ellipse((c - 5.5 * s, cy - 5.5 * s, c + 5.5 * s, cy + 5.5 * s), fill=0)
    d.ellipse((c - 3.5 * s, cy - 3.5 * s, c + 3.5 * s, cy + 3.5 * s), fill=255)


def main():
    out = sys.argv[1]
    size = int(sys.argv[2]) if len(sys.argv) > 2 else SIZE
    os.makedirs(out, exist_ok=True)
    for name, fn in (("recRecord.png", record), ("recStop.png", stop), ("recShot.png", shot),
                     ("recStream.png", stream), ("recSettings.png", settings)):
        icon(shape(fn, size)).save(os.path.join(out, name))
        print(os.path.join(out, name))


if __name__ == "__main__":
    main()
