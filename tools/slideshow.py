"""Builds the Marketplace blade's slideshow pictures (SlopDash's banner,
src/theme/blades1888.cpp StartSlideshow) from the images the user kept in
tools/pick_images.py: the ones that fit the banner box (about its shape,
250+ wide), each whole in a 339 x 213 picture (the 345 x 219 box less its
outline), the band above and below a blurred, darkened copy of it. Cropping
to fill cut the wider tiles' text ("More than 25...", "Diamond Card").

    python tools/slideshow.py <dir with img/> <out dir>

The pictures go to <theme folder>\\slideshow on the console as 01.jpg...
"""
import os
import sys

from PIL import Image, ImageEnhance, ImageFilter

W, H = 339, 213


def fits(size):
    w, h = size
    return w >= 250 and 1.3 <= w / h <= 2.2


def slide(im):
    w, h = im.size
    t = W / H
    if w / h > t:
        nw = round(h * t)
        bg = im.crop(((w - nw) // 2, 0, (w - nw) // 2 + nw, h))
    else:
        nh = round(w / t)
        bg = im.crop((0, (h - nh) // 2, w, (h - nh) // 2 + nh))
    bg = bg.resize((W, H), Image.LANCZOS).filter(ImageFilter.GaussianBlur(10))
    bg = ImageEnhance.Brightness(bg).enhance(0.55)
    s = min(W / w, H / h)
    fw, fh = round(w * s), round(h * s)
    bg.paste(im.resize((fw, fh), Image.LANCZOS), ((W - fw) // 2, (H - fh) // 2))
    return bg


def main():
    src, out = os.path.join(sys.argv[1], "img"), sys.argv[2]
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        if f.endswith(".jpg"):
            os.remove(os.path.join(out, f))
    kept = [f for f in sorted(os.listdir(src)) if fits(Image.open(os.path.join(src, f)).size)]
    for k, f in enumerate(kept, 1):
        im = Image.open(os.path.join(src, f))
        im.seek(0)
        slide(im.convert("RGB")).save(os.path.join(out, "%02d.jpg" % k), quality=92)
    print("%d slides in %s" % (len(kept), out))


if __name__ == "__main__":
    main()
