"""XMA (version 1, WAVE_FORMAT_XMA 0x165) to XMA2 (0x166) without re-encoding.

The dashboards' and xam's sounds are XMA1 files; the XDK's XAudio2 (which the
XDK's XUI sound class plays through) takes XMA2 only. The encoded packets are
the same; what differs is the format chunk (XMA2WAVEFORMATEX, xma2defs.h), the
seek table (one big-endian DWORD per block: samples decoded by its end), and
each 2 KB packet's header, whose top 6 bits are a sequence number in XMA1 and
the count of frames starting in the packet in XMA2.

    python tools/xma2.py <in.xma> <out.xma>
"""
import struct
import sys

PACKET = 2048
SAMPLES_PER_FRAME = 512


def chunks(b):
    out, q = {}, 12
    while q + 8 <= len(b):
        cid, ln = b[q:q + 4], struct.unpack("<I", b[q + 4:q + 8])[0]
        out[cid] = b[q + 8:q + 8 + ln]
        q += 8 + ln + (ln & 1)
    return out


def frame_starts(data):
    """The packet each frame starts in, from the frames' 15-bit lengths."""
    packets = len(data) // PACKET
    bits = packets * (PACKET - 4) * 8

    def bit_at(i):                  # i: a bit of the payload (headers skipped)
        p, r = divmod(i, (PACKET - 4) * 8)
        byte = data[p * PACKET + 4 + r // 8]
        return (byte >> (7 - r % 8)) & 1

    def read(i, n):
        v = 0
        for k in range(n):
            v = (v << 1) | bit_at(i + k)
        return v
    starts = []
    first = (struct.unpack(">I", data[0:4])[0] >> 11) & 0x7FFF
    pos = first
    while pos + 15 <= bits:
        length = read(pos, 15)
        if length == 0x7FFF or length == 0:
            # the rest of this packet is padding: the next frame starts at the
            # next packet's own offset
            p = pos // ((PACKET - 4) * 8) + 1
            if p >= packets:
                break
            off = (struct.unpack(">I", data[p * PACKET:p * PACKET + 4])[0] >> 11) & 0x7FFF
            if off == 0x7FFF:
                break
            pos = p * (PACKET - 4) * 8 + off
            continue
        starts.append(pos // ((PACKET - 4) * 8))
        pos += length
    return starts


def convert(b):
    c = chunks(b)
    f = c[b"fmt "]
    tag = struct.unpack("<H", f[:2])[0]
    if tag != 0x165:
        return None
    _, bits, _, _, nstreams, loop_count, _ = struct.unpack("<HHHHHBB", f[:12])
    channels, rate, avg = 0, 48000, 0
    for i in range(nstreams):
        pbps, srate, ls, le, sub, ch, mask = struct.unpack("<IIIIBBH", f[12 + 20 * i:32 + 20 * i])
        channels += ch
        rate = srate
        avg += pbps
    data = bytearray(c[b"data"])
    starts = frame_starts(bytes(data))
    packets = len(data) // PACKET
    for p in range(packets):
        h = struct.unpack(">I", data[p * PACKET:p * PACKET + 4])[0]
        count = sum(1 for s in starts if s == p)
        h = (h & 0x03FFFFFF) | (min(count, 63) << 26)
        data[p * PACKET:p * PACKET + 4] = struct.pack(">I", h)
    samples = len(starts) * SAMPLES_PER_FRAME
    mask = {1: 0x4, 2: 0x3}.get(channels, 0x3)
    fmt = struct.pack("<HHIIHHH", 0x166, channels, rate, avg, channels * 2, 16, 34)
    fmt += struct.pack("<HIIIIIIIBBH", nstreams, mask, samples, len(data), 0, samples, 0, 0, 0, 4, 1)
    seek = struct.pack(">I", samples)
    body = b"WAVE"
    for cid, payload in ((b"fmt ", fmt), (b"seek", seek), (b"data", bytes(data))):
        body += cid + struct.pack("<I", len(payload)) + payload + (b"\0" if len(payload) & 1 else b"")
    return b"RIFF" + struct.pack("<I", len(body)) + body, len(starts), c.get(b"seek", b"")


if __name__ == "__main__":
    out = convert(open(sys.argv[1], "rb").read())
    if out:
        open(sys.argv[2], "wb").write(out[0])
        print("%s: %d frames" % (sys.argv[2], out[1]))
