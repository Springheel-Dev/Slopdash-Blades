"""Applies a system update's XEX delta patch (.xexp) to its base XEX and dumps
the patched image's resources, e.g. the 2.0.6717 Guide from the 2.0.1888 one:

    python tools/xexpatch.py <base.xex> <patch.xexp> <out dir>

A patch holds (as Xenia's XexModule::ApplyPatch reads it) a header delta, in
its delta descriptor, and an image delta, as its compressed data: each a list
of entries {old addr, new addr, length, compressed length} that zero-fill
(compressed 0), copy (1) or LZX-decode against the old bytes as reference.
Everything it writes holds Microsoft's code and art: it stays local.
"""
import hashlib
import os
import struct
import sys

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xexres  # noqa: E402

RETAIL = xexres.RETAIL


def headers(d):
    n = struct.unpack(">I", d[20:24])[0]
    return dict(struct.unpack(">II", d[24 + 8 * i:32 + 8 * i]) for i in range(n))


def aes_ecb(key, data):
    return Cipher(algorithms.AES(key), modes.ECB()).decryptor().update(data)


def aes_cbc(key, data):
    data = data[:len(data) // 16 * 16]
    return Cipher(algorithms.AES(key), modes.CBC(b"\0" * 16)).decryptor().update(data)


def session_key(d):
    secoff = struct.unpack(">I", d[16:20])[0]
    return aes_ecb(RETAIL, d[secoff + 0x150:secoff + 0x160])


def chained(plain, size, digest, chunked):
    """The data in a hash-chained run of blocks (compression 2 and 3)."""
    out = bytearray()
    pos = 0
    while size:
        block = plain[pos:pos + size]
        if hashlib.sha1(block).digest() != digest:
            raise ValueError("block hash mismatch at %#x" % pos)
        nsize, digest = struct.unpack(">I20s", block[:24])
        if chunked:
            p = 24
            while True:
                c = struct.unpack(">H", block[p:p + 2])[0]
                p += 2
                if c == 0:
                    break
                out += block[p:p + c]
                p += c
        else:
            out += block[24:]
        pos += size
        size = nsize
    return bytes(out)


def image(d, key=None):
    """A base XEX's plain image (compression 1 or 2)."""
    dataoff = struct.unpack(">I", d[8:12])[0]
    secoff = struct.unpack(">I", d[16:20])[0]
    image_size = struct.unpack(">I", d[secoff + 4:secoff + 8])[0]
    fmt = headers(d)[0x3FF]
    info_size, enc, comp = struct.unpack(">IHH", d[fmt:fmt + 8])
    body = d[dataoff:]
    plain = aes_cbc(key or session_key(d), body) if enc else body
    if comp == 1:
        out = bytearray()
        p = 0
        for i in range((info_size - 8) // 8):
            ds, zs = struct.unpack(">II", d[fmt + 8 + 8 * i:fmt + 16 + 8 * i])
            out += plain[p:p + ds] + b"\0" * zs
            p += ds
        return bytes(out[:image_size].ljust(image_size, b"\0"))
    if comp == 2:
        window, size, digest = struct.unpack(">II20s", d[fmt + 8:fmt + 36])
        stream = chained(plain, size, digest, True)
        return xexres.lzx(stream, window.bit_length() - 1, image_size)
    raise ValueError("compression %d" % comp)


def apply_delta(dest, patch, window_bits):
    """Applies a delta list to dest (a bytearray) in place."""
    p = 0
    while p + 12 <= len(patch):
        old, new, ulen, clen = struct.unpack(">IIHH", patch[p:p + 12])
        if not (old or new or ulen or clen):
            break
        if clen == 0:
            dest[new:new + ulen] = b"\0" * ulen
            p += 12
        elif clen == 1:
            dest[new:new + ulen] = dest[old:old + ulen]
            p += 12
        else:
            ref = bytes(dest[old:old + ulen])
            dest[new:new + ulen] = xexres.lzx(bytes(patch[p + 12:p + 12 + clen]), window_bits, ulen, ref)
            p += 12 + clen


def patch(base, xexp):
    ph = headers(xexp)
    desc = ph[0x5FF]
    (dsize, tver, sver, digest_src, key_src, tgt_hdr_size, hs_off, hs_size, ht_off,
     is_off, is_size, it_off) = struct.unpack(">III20s16sIIIIIII", xexp[desc:desc + 0x4C])
    bkey = session_key(base)
    # The target's headers.
    hdr = bytearray(tgt_hdr_size)
    hdr[ht_off:ht_off + hs_size] = base[hs_off:hs_off + hs_size]
    fmt = ph[0x3FF]
    info_size, enc, comp, window, size, digest = struct.unpack(">IHHII20s", xexp[fmt:fmt + 36])
    assert comp == 3, comp
    wbits = window.bit_length() - 1
    apply_delta(hdr, xexp[desc + 0x4C:desc + dsize], wbits)
    assert hdr[:4] == b"XEX2", hdr[:16]
    secoff = struct.unpack(">I", hdr[16:20])[0]
    tgt_size = struct.unpack(">I", hdr[secoff + 4:secoff + 8])[0]
    # The target's image.
    img = bytearray(max(tgt_size, it_off + is_size))
    img[it_off:it_off + is_size] = image(base, bkey)[is_off:is_off + is_size]
    dataoff = struct.unpack(">I", xexp[8:12])[0]
    body = xexp[dataoff:]
    # The patch data's key: the patch's own key field, decrypted with the
    # target's session key (the retail key opens the target's, not the patch's).
    pkey = aes_ecb(session_key(hdr), xexp[struct.unpack(">I", xexp[16:20])[0] + 0x150:][:16])
    data = chained(aes_cbc(pkey, body) if enc else body, size, digest, False)
    apply_delta(img, data, wbits)
    return bytes(hdr), bytes(img[:tgt_size])


if __name__ == "__main__":
    base = open(sys.argv[1], "rb").read()
    xexp = open(sys.argv[2], "rb").read()
    hdr, img = patch(base, xexp)
    out = sys.argv[3]
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "headers.bin"), "wb").write(hdr)
    open(os.path.join(out, "image.bin"), "wb").write(img)
    h = headers(hdr)
    secoff = struct.unpack(">I", hdr[16:20])[0]
    load = struct.unpack(">I", hdr[secoff + 0x110:secoff + 0x114])[0]
    # 9199's patches (2026-11-03): the patched header's security info comes
    # out with load address 0 and its resource table unreadable (hud, vk,
    # gamerprofile...), though the image patches and its packages read. Not
    # understood yet; the image base (optional header 0x10201) gives the
    # load address, and the image's XUIZ packages are found by their magic.
    if not load and 0x10201 in h:
        load = h[0x10201]
    print("image %d bytes, load %#x, PE %r" % (len(img), load, img[:2]))
    found = False
    if 0x2FF in h:
        o = h[0x2FF]
        rs = struct.unpack(">I", hdr[o:o + 4])[0]
        for i in range((rs - 4) // 16 if 0 < rs < 0x400 else 0):
            name, addr, sz = struct.unpack(">8sII", hdr[o + 4 + 16 * i:o + 20 + 16 * i])
            name = name.rstrip(b"\0").decode("latin-1")
            blob = img[addr - load:addr - load + sz]
            if not 0 <= addr - load < len(img) or blob[:4] not in (b"XUIZ", b"XDBF"):
                continue
            open(os.path.join(out, name + ".bin"), "wb").write(blob)
            print("  resource %s %d bytes %r" % (name, sz, blob[:4]))
            found = True
    if not found:
        p = img.find(b"XUIZ")
        while p >= 0:
            total = struct.unpack(">I", img[p + 8:p + 12])[0]
            if 22 < total <= len(img) - p:
                open(os.path.join(out, "xuiz_%06X.bin" % p), "wb").write(img[p:p + total])
                print("  XUIZ package at image offset %#x, %d bytes (by its magic)" % (p, total))
                p += total
            else:
                p += 4
            p = img.find(b"XUIZ", p)
