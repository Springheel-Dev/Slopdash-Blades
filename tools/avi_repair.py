"""Finishes a screen recording the recorder never closed (it froze, or the
console was switched off): the frames are all there, but the header still
says none and there's no index. Walks the '00dc' chunks after the header,
stops at the first one that's cut short, then writes the header and 'idx1'
the way src/core/mjpeg.cpp's AviWriter does.

    python tools/avi_repair.py <in.avi> <out.avi>
"""
import struct
import sys

HEADER = 224            # AviWriter::Header()'s size: everything up to the 'movi' tag's end


def repair(data):
    w, h = struct.unpack_from("<II", data, 64)          # avih: width, height
    fps = struct.unpack_from("<I", data, 132)[0] or 30  # strh: rate
    chunks, pos = [], HEADER
    while pos + 8 <= len(data):
        tag, size = data[pos:pos + 4], struct.unpack_from("<I", data, pos + 4)[0]
        end = pos + 8 + size
        if tag != b"00dc" or end > len(data) or data[pos + 8:pos + 10] != b"\xff\xd8":
            break
        chunks.append((pos, size))
        pos = end + (size & 1)
    movie = pos - HEADER
    largest = max((s for _, s in chunks), default=0)
    n = len(chunks)
    index = b"idx1" + struct.pack("<I", 16 * n) + b"".join(
        b"00dc" + struct.pack("<III", 0x10, p - (HEADER - 4), s) for p, s in chunks)
    head = bytearray(data[:HEADER])
    struct.pack_into("<I", head, 4, HEADER - 8 + movie + len(index))   # RIFF size
    struct.pack_into("<I", head, 36, largest * fps)                    # avih: bytes a second
    struct.pack_into("<I", head, 48, n)                                # avih: frames
    struct.pack_into("<I", head, 60, largest + 8)                      # avih: buffer
    struct.pack_into("<I", head, 140, n)                               # strh: length
    struct.pack_into("<I", head, 144, largest + 8)                     # strh: buffer
    struct.pack_into("<I", head, HEADER - 8, 4 + movie)                # LIST movi size
    return bytes(head) + data[HEADER:pos] + index, n, w, h, fps


def main():
    data = open(sys.argv[1], "rb").read()
    out, n, w, h, fps = repair(data)
    open(sys.argv[2], "wb").write(out)
    print("%d frames (%dx%d, %d fps, %.1f s), %d of %d bytes kept" % (n, w, h, fps, n / float(fps), len(out), len(data)))


if __name__ == "__main__":
    main()
