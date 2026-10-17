"""Checks XMA2 files (tests/test_xma.cpp's conversions) against the XDK's
xma2defs.h, field by field, before the console plays one: a malformed one
turned the console off once (0.0.113).

    python tools/xma2check.py <original XMA1 dir> <converted dir>

For each file: the format chunk (XMA2WAVEFORMATEX: tag 0x166, cbSize 34, one
stream, 16 bits, block align = channels x 2, the channel count and rate the
XMA1 file had, one block holding the whole data, SamplesEncoded = the seek
table's entry = frames x 512, PlayBegin + PlayLength within it); the data
starting 2048-aligned in the file; every packet's header (metadata 1, skip 0,
first-frame offset inside the packet); and the frames, walked by their own
15-bit lengths, starting exactly where each packet's header says and as many
in each packet as its header counts; the packets' frame data the same bytes
as the XMA1 file's.
"""
import os
import struct
import sys

PACKET, SAMPLES = 2048, 512
PAYLOAD_BITS = (PACKET - 4) * 8


def chunks(b):
    assert b[:4] == b"RIFF" and b[8:12] == b"WAVE", "not RIFF WAVE"
    out, q = {}, 12
    while q + 8 <= len(b):
        cid, ln = b[q:q + 4], struct.unpack("<I", b[q + 4:q + 8])[0]
        out[cid] = (q + 8, b[q + 8:q + 8 + ln])
        q += 8 + ln + (ln & 1)
    assert q == len(b), "chunks end at %d of %d" % (q, len(b))
    return out


def bit(data, i):
    p, r = divmod(i, PAYLOAD_BITS)
    return (data[p * PACKET + 4 + r // 8] >> (7 - r % 8)) & 1


def bits(data, i, n):
    v = 0
    for k in range(n):
        v = (v << 1) | bit(data, i + k)
    return v


def check(orig, conv):
    o, c = chunks(orig), chunks(conv)
    of = o[b"fmt "][1]
    ochannels, orate = of[12 + 17], struct.unpack("<I", of[12 + 4:12 + 8])[0]
    fmt = c[b"fmt "][1]
    (tag, ch, rate, avg, align, bps, cb, streams, mask, enc, block, pbeg, plen, lbeg, llen, lcount, ver,
     blocks) = struct.unpack("<HHIIHHHHIIIIIIIBBH", fmt)
    assert len(fmt) == 52, "fmt %d bytes" % len(fmt)
    assert tag == 0x166 and cb == 34 and streams == 1 and bps == 16, (tag, cb, streams, bps)
    assert ch == ochannels and rate == orate, ("channels/rate", ch, rate, ochannels, orate)
    assert align == ch * 2, ("block align", align)
    assert mask == (0x4 if ch == 1 else 0x3), ("mask", mask)
    assert blocks == 1 and lbeg == 0 and llen == 0 and lcount == 0, ("loop/blocks", blocks, lbeg, llen, lcount)
    at, data = c[b"data"]
    assert at % 2048 == 0, "data at %d" % at
    assert block == len(data) and len(data) % PACKET == 0 and len(data) // PACKET <= 4095, ("block", block)
    seek = c[b"seek"][1]
    assert len(seek) == 4 and struct.unpack(">I", seek)[0] == enc, "seek table"
    assert pbeg == 0 and pbeg + plen <= enc, ("play", pbeg, plen, enc)
    packets = len(data) // PACKET
    od = o[b"data"][1]
    for p in range(packets):
        assert data[p * PACKET + 4:(p + 1) * PACKET] == od[p * PACKET + 4:(p + 1) * PACKET], "payload %d changed" % p
    heads = [data[p * PACKET:p * PACKET + 4] for p in range(packets)]
    counts = [h[0] >> 2 for h in heads]
    offsets = [((h[0] & 3) << 13) | (h[1] << 5) | (h[2] >> 3) for h in heads]
    for p, h in enumerate(heads):
        assert h[2] & 7 == 1, "packet %d metadata %d" % (p, h[2] & 7)
        assert h[3] == 0, "packet %d skip %d" % (p, h[3])
        # (a packet no frame starts in - the last, its padding - may say so with
        # any offset past its end: the XMA1 files' own, e.g. dash_Blink's 16384)
        assert offsets[p] < PAYLOAD_BITS or counts[p] == 0, "packet %d offset %d" % (p, offsets[p])
    # The frames, by their lengths, from packet 0's first frame.
    seen = [0] * packets
    starts = {}
    pos, total = offsets[0], packets * PAYLOAD_BITS
    frames = 0
    while pos + 15 <= total:
        ln = bits(data, pos, 15)
        if ln in (0, 0x7FFF):
            p = pos // PAYLOAD_BITS + 1
            if p >= packets or offsets[p] == 0x7FFF:
                break
            pos = p * PAYLOAD_BITS + offsets[p]
            continue
        p = pos // PAYLOAD_BITS
        starts.setdefault(p, pos - p * PAYLOAD_BITS)
        seen[p] += 1
        frames += 1
        pos += ln
    for p in range(packets):
        assert seen[p] == counts[p], "packet %d: header says %d frames, %d start there" % (p, counts[p], seen[p])
        if counts[p]:
            assert starts[p] == offsets[p], "packet %d: first frame at %d, header %d" % (p, starts[p], offsets[p])
    assert frames * SAMPLES == enc == plen, ("samples", frames * SAMPLES, enc, plen)
    return "%d ch %d Hz, %d packets, %d frames, %.2f s" % (ch, rate, packets, frames, enc / rate)


def main():
    bad = 0
    for name in sorted(os.listdir(sys.argv[2])):
        try:
            info = check(open(os.path.join(sys.argv[1], name), "rb").read(),
                         open(os.path.join(sys.argv[2], name), "rb").read())
            print("ok   %-28s %s" % (name, info))
        except AssertionError as e:
            bad += 1
            print("BAD  %-28s %s" % (name, e))
    print("%d bad" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
