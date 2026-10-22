"""Takes a screenshot of the console over XBDM (port 730) and saves it as a PNG.

    python tools/xbshot.py <console ip> <out.png>

XBDM's "screenshot" sends a line describing the front buffer (pitch, width,
height, format, framebuffersize...) and then the buffer itself: 32-bit pixels
in the GPU's tiled layout (XGAddress2DTiledOffset in the XDK's xgraphics.h).
They're untiled here and written as an RGB PNG.
"""
import socket
import struct
import sys
import zlib


def tiled_offset(x, y, width, log_bpp=2):
    # xgraphics.h XGAddress2DTiledOffset, in texels.
    aligned = (width + 31) & ~31
    macro = ((x >> 5) + (y >> 5) * (aligned >> 5)) << (log_bpp + 7)
    micro = ((x & 7) + ((y & 6) << 2)) << log_bpp
    off = macro + ((micro & ~15) << 1) + (micro & 15) + ((y & 8) << (3 + log_bpp)) + ((y & 1) << 4)
    return (((off & ~511) << 3) + ((off & 448) << 2) + (off & 63) +
            ((y & 16) << 7) + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6)) >> log_bpp


def png(path, w, h, rows):
    def chunk(t, d):
        c = t + d
        return struct.pack(">I", len(d)) + c + struct.pack(">I", zlib.crc32(c) & 0xFFFFFFFF)
    raw = b"".join(b"\0" + r for r in rows)
    data = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
    open(path, "wb").write(data)


def grab(host):
    k = socket.create_connection((host, 730), timeout=30)
    f = k.makefile("rb")
    f.readline()                                    # 201- connected
    k.sendall(b"screenshot\r\n")
    status = f.readline().decode("latin-1").strip()
    if not status.startswith("203"):
        raise RuntimeError(status)
    info_line = f.readline().decode("latin-1").strip()
    info = {}
    for part in info_line.replace(",", " ").split():
        if "=" in part:
            key, value = part.split("=", 1)
            info[key.lower()] = int(value, 0)
    size = info["framebuffersize"]
    buf = bytearray()
    while len(buf) < size:
        chunk = f.read(min(1 << 16, size - len(buf)))
        if not chunk:
            break
        buf += chunk
    k.close()
    return info_line, info, bytes(buf)


def px_8888(b):
    return (b[2], b[1], b[0])          # B, G, R, X as it arrives


def px_2101010(b):
    # A2 R10 G10 B10 in a little-endian word: the top 8 bits of each (games
    # draw to it; XBDM gives it the same format code as the dashboard's 8888).
    v = b[0] | (b[1] << 8) | (b[2] << 16) | (b[3] << 24)
    return ((v >> 22) & 255, (v >> 12) & 255, (v >> 2) & 255)


FORMAT_8888 = 0x18280186     # the front buffer's format code with SlopDash's 8-bit buffer (2026-10-14)


def pick_format(info, buf):
    """8:8:8:8 or 2:10:10:10. XBDM reports the same format code for both
    (SlopDash's 8-bit buffer and Halo 3's 10-bit one, 2026-10-21), so the
    pixels decide. 2:10:10:10 needs both: its 2 alpha bits (the top of the
    word) all one value, and the clearly smoother picture. Measured on real
    frames: Halo 3, alpha bits 100% one value and 2:10:10:10 0.18x as rough;
    SlopDash, its top bits 73% one value and 2:10:10:10 9.9x as rough. (Smoothness
    alone was once fooled by a smooth gradient in the picture viewer, and
    SlopDash's top byte isn't a constant alpha.) Otherwise 8:8:8:8."""
    w, h, mem_w = info["width"], info["height"], info["pitch"] // 4
    top2 = {}
    rough = {px_8888: 0, px_2101010: 0}
    for y in range(8, h - 8, max(1, h // 40)):
        for x in range(8, w - 9, max(1, w // 40)):
            a = tiled_offset(x, y, mem_w) * 4
            c = tiled_offset(x + 1, y, mem_w) * 4
            if c + 4 > len(buf) or a + 4 > len(buf):
                continue
            top2[buf[a + 3] >> 6] = top2.get(buf[a + 3] >> 6, 0) + 1
            for fn in rough:
                pa, pc = fn(buf[a:a + 4]), fn(buf[c:c + 4])
                rough[fn] += sum(abs(i - j) for i, j in zip(pa, pc))
    if not top2:
        return px_8888
    alpha_constant = max(top2.values()) >= 0.99 * sum(top2.values())
    if alpha_constant and rough[px_2101010] < 0.5 * rough[px_8888]:
        return px_2101010
    return px_8888


def save(out, info, buf):
    """The front buffer as an RGB PNG."""
    w, h, pitch = info["width"], info["height"], info["pitch"]
    mem_w = pitch // 4                              # texels per row in memory
    fn = pick_format(info, buf)
    rows = []
    for y in range(h):
        row = bytearray(w * 3)
        for x in range(w):
            o = tiled_offset(x, y, mem_w) * 4      # the front buffer is always tiled
            if o + 4 > len(buf):
                continue
            row[x * 3:x * 3 + 3] = bytes(fn(buf[o:o + 4]))
        rows.append(bytes(row))
    png(out, w, h, rows)


def main():
    host, out = sys.argv[1], sys.argv[2]
    line, info, buf = grab(host)
    print(line)
    save(out, info, buf)
    print("%s: %d x %d (%d bytes received of %d)" % (out, info["width"], info["height"], len(buf),
                                                     info["framebuffersize"]))


if __name__ == "__main__":
    main()
