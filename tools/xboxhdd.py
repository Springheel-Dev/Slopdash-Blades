"""Reads an original Xbox hard disk image (raw, or xemu's qcow2) and lists or
extracts its FATX partitions' files, e.g. the dashboard on C:.

    python tools/xboxhdd.py <image> list [C|E|X|Y|Z]
    python tools/xboxhdd.py <image> extract <C|E|...> <out dir> [path prefix]

The files are the image owner's (the dashboard's are Microsoft's): what this
writes stays local and is never committed.
"""
import os
import struct
import sys


class Qcow2:
    """Read-only qcow2 (versions 2 and 3, no compression, no backing file)."""

    def __init__(self, f):
        self.f = f
        h = self.read_raw(0, 104)
        magic, ver = struct.unpack(">4sI", h[:8])
        assert magic == b"QFI\xfb", magic
        (self.cluster_bits,) = struct.unpack(">I", h[20:24])
        (self.size,) = struct.unpack(">Q", h[24:32])
        (crypt, l1_size) = struct.unpack(">II", h[32:40])
        (l1_off,) = struct.unpack(">Q", h[40:48])
        assert crypt == 0, "encrypted image"
        self.cluster = 1 << self.cluster_bits
        self.l2_entries = self.cluster // 8
        self.l1 = struct.unpack(">%dQ" % l1_size, self.read_raw(l1_off, 8 * l1_size))
        self.l2_cache = {}

    def read_raw(self, off, n):
        self.f.seek(off)
        return self.f.read(n)

    def host(self, guest):
        """The file offset of a guest offset's cluster, or None if unallocated."""
        idx = guest >> self.cluster_bits
        l1 = self.l1[idx // self.l2_entries] & 0x00FFFFFFFFFFFE00
        if not l1:
            return None
        l2 = self.l2_cache.get(l1)
        if l2 is None:
            l2 = struct.unpack(">%dQ" % self.l2_entries, self.read_raw(l1, self.cluster))
            self.l2_cache[l1] = l2
        e = l2[idx % self.l2_entries]
        assert not e & (1 << 62), "compressed clusters aren't supported"
        if e & 1 and not e & 0x00FFFFFFFFFFFE00:
            return None                         # reads as zeros
        off = e & 0x00FFFFFFFFFFFE00
        return off or None

    def read(self, off, n):
        out = bytearray()
        while n > 0:
            within = off & (self.cluster - 1)
            k = min(n, self.cluster - within)
            h = self.host(off)
            out += self.read_raw(h + within, k) if h is not None else bytes(k)
            off += k
            n -= k
        return bytes(out)


class Raw:
    def __init__(self, f):
        self.f = f

    def read(self, off, n):
        self.f.seek(off)
        return self.f.read(n).ljust(n, b"\0")


# The retail layout (the first 8 GB; F: and G: would follow on bigger disks).
PARTITIONS = {
    "X": (0x00080000, 0x2EE00000),
    "Y": (0x2EE80000, 0x2EE00000),
    "Z": (0x5DC80000, 0x2EE00000),
    "C": (0x8CA80000, 0x1F400000),
    "E": (0xABE80000, 0x131F00000),
}


class Fatx:
    def __init__(self, disk, start, size):
        self.d = disk
        self.start = start
        h = disk.read(start, 18)
        magic, vol, spc, copies = struct.unpack("<4sIIH", h[:14])
        assert magic == b"FATX", "no FATX at %#x (%r)" % (start, magic)
        self.cluster = spc * 512
        clusters = size // self.cluster + 1
        self.wide = clusters >= 0xFFF0
        fat_bytes = clusters * (4 if self.wide else 2)
        fat_bytes = (fat_bytes + 0xFFF) & ~0xFFF
        self.fat_at = start + 0x1000
        self.data_at = self.fat_at + fat_bytes
        self.fat_cache = {}

    def next(self, c):
        size = 4 if self.wide else 2
        page = (c * size) // 0x10000
        blob = self.fat_cache.get(page)
        if blob is None:
            blob = self.d.read(self.fat_at + page * 0x10000, 0x10000)
            self.fat_cache[page] = blob
        o = (c * size) % 0x10000
        v = struct.unpack("<I" if self.wide else "<H", blob[o:o + size])[0]
        end = 0xFFFFFFF0 if self.wide else 0xFFF0
        return None if v >= end or v == 0 else v

    def chain(self, c):
        seen = set()
        while c is not None and c not in seen:
            seen.add(c)
            yield c
            c = self.next(c)

    def cluster_at(self, c):
        return self.data_at + (c - 1) * self.cluster

    def read_chain(self, c, size=None):
        out = bytearray()
        for k in self.chain(c):
            out += self.d.read(self.cluster_at(k), self.cluster)
            if size is not None and len(out) >= size:
                break
        return bytes(out[:size] if size is not None else out)

    def entries(self, c=1):
        data = self.read_chain(c)
        for i in range(0, len(data), 64):
            e = data[i:i + 64]
            n = e[0]
            if n in (0x00, 0xFF):
                break
            if n == 0xE5 or n > 42:
                continue                        # deleted
            attr = e[1]
            name = e[2:2 + n].decode("latin-1")
            first, size = struct.unpack("<II", e[44:52])
            yield name, bool(attr & 0x10), first, size

    def walk(self, c=1, path=""):
        for name, is_dir, first, size in self.entries(c):
            p = path + "\\" + name
            yield p, is_dir, first, size
            if is_dir and first:
                yield from self.walk(first, p)


def open_disk(path):
    f = open(path, "rb")
    return Qcow2(f) if f.read(4) == b"QFI\xfb" else Raw(f)


if __name__ == "__main__":
    disk = open_disk(sys.argv[1])
    cmd = sys.argv[2]
    if cmd == "list":
        for letter in (sys.argv[3:4] or sorted(PARTITIONS)):
            start, size = PARTITIONS[letter]
            try:
                fs = Fatx(disk, start, size)
            except AssertionError as e:
                print("%s: %s" % (letter, e))
                continue
            print("%s: cluster %d bytes" % (letter, fs.cluster))
            for p, is_dir, first, size in fs.walk():
                print("  %s%s %s" % (letter, p, "<dir>" if is_dir else size))
    elif cmd == "extract":
        letter, out = sys.argv[3], sys.argv[4]
        prefix = sys.argv[5].lower() if len(sys.argv) > 5 else ""
        start, size = PARTITIONS[letter]
        fs = Fatx(disk, start, size)
        for p, is_dir, first, fsize in fs.walk():
            if is_dir or not p.lower().startswith(prefix):
                continue
            dest = os.path.join(out, *p.strip("\\").split("\\"))
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            open(dest, "wb").write(fs.read_chain(first, fsize) if fsize else b"")
            print(p, fsize)
