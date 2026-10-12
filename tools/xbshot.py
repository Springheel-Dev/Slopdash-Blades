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


def save(out, info, buf):
    """The front buffer as an RGB PNG."""
    w, h, pitch = info["width"], info["height"], info["pitch"]
    mem_w = pitch // 4                              # texels per row in memory
    rows = []
    for y in range(h):
        row = bytearray(w * 3)
        for x in range(w):
            o = tiled_offset(x, y, mem_w) * 4      # the front buffer is always tiled
            if o + 4 > len(buf):
                continue
            # As it arrives: B, G, R, X.
            row[x * 3:x * 3 + 3] = bytes((buf[o + 2], buf[o + 1], buf[o]))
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
