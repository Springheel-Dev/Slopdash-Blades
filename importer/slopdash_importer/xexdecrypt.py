"""The SlopDash Importer's XEX decryption: a retail .xex as it comes off the
console (its body encrypted) made into the same file unencrypted, which is
what the importer's build reads. Nothing else changes: the headers stay where
they are, the body is decrypted in place, and the file format header says
"not encrypted". Compression is left alone.

The key: the file's own image key (security info + 0x150), decrypted with one
of the XEX keys (AES-128-ECB); the body (from the PE data offset to the end) is
AES-128-CBC with that key and a zero IV. Most of 2.0.1888's files use the
retail key, its xam.xex the older XEX1 key: each is tried, and the first
compressed block's SHA-1, which the file format header holds, says which.

As a tool:  python -m slopdash_importer.xexdecrypt <in.xex> <out.xex>
"""
import hashlib
import struct
import sys

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

# The XEX keys, publicly documented (Free60, Xenia, XexTool): retail, then
# XEX1 (early system files, such as 2.0.1888's xam.xex).
KEYS = (bytes.fromhex("20B185A59D28FDC340583FBB0896BF91"), bytes.fromhex("A26C10F71FD935E98B99922CE9321572"))
FILE_FORMAT = 0x000003FF


class XexError(ValueError):
    pass


def _layout(data):
    if len(data) < 24 or data[:4] != b"XEX2":
        raise XexError("not an XEX2 file")
    data_off, sec_off, count = struct.unpack(">I", data[8:12])[0], struct.unpack(">I", data[16:20])[0], \
        struct.unpack(">I", data[20:24])[0]
    headers = dict(struct.unpack(">II", data[24 + 8 * i:32 + 8 * i]) for i in range(count))
    fmt = headers.get(FILE_FORMAT)
    if fmt is None or not (0 < data_off <= len(data)) or sec_off + 0x160 > len(data) or fmt + 8 > len(data):
        raise XexError("damaged XEX headers")
    return data_off, sec_off, fmt


def is_encrypted(data):
    """Whether data is an XEX2 file with an encrypted body."""
    try:
        _, _, fmt = _layout(data)
    except XexError:
        return False
    return struct.unpack(">H", data[fmt + 4:fmt + 6])[0] == 1


def decrypt(data):
    """data (an encrypted retail XEX2) with its body decrypted; XexError if it
    isn't one, or the result doesn't check out."""
    data_off, sec_off, fmt = _layout(data)
    enc, comp = struct.unpack(">HH", data[fmt + 4:fmt + 8])
    if enc != 1:
        raise XexError("not encrypted")
    if comp != 2:
        raise XexError("not LZX-compressed (compression %d)" % comp)
    size, digest = struct.unpack(">I20s", data[fmt + 12:fmt + 36])      # the first block
    body_len = (len(data) - data_off) // 16 * 16
    if size > body_len:
        raise XexError("damaged XEX headers")
    for xex_key in KEYS:
        image_key = Cipher(algorithms.AES(xex_key), modes.ECB()).decryptor().update(
            data[sec_off + 0x150:sec_off + 0x160])
        first = Cipher(algorithms.AES(image_key), modes.CBC(b"\0" * 16)).decryptor().update(
            data[data_off:data_off + size])
        if hashlib.sha1(first).digest() == digest:
            break
    else:
        raise XexError("no XEX key decrypts it (not an Xbox 360 system file?)")
    plain = Cipher(algorithms.AES(image_key), modes.CBC(b"\0" * 16)).decryptor().update(
        data[data_off:data_off + body_len])
    out = bytearray(data)
    out[data_off:data_off + body_len] = plain
    out[fmt + 4:fmt + 6] = b"\0\0"      # encryption: none
    return bytes(out)


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[-1].strip())
        return 2
    with open(argv[1], "rb") as f:
        data = f.read()
    try:
        out = decrypt(data)
    except XexError as e:
        print("%s: %s" % (argv[1], e))
        return 1
    with open(argv[2], "wb") as f:
        f.write(out)
    print("%s: decrypted to %s" % (argv[1], argv[2]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
