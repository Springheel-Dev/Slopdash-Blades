"""Copies SlopDash (and optionally RetroGuide / the Guide package) to the console,
checks the sizes, restarts SlopDash and waits until it's running again.

    python tools/xbdeploy.py <console ip> [rd] [guide] [pkg <file>] [norestart]

rd: build/SlopDash.xex (as the console's RetroDash.xex); guide: plugin/build/RetroGuide.xex (loads at the
console's next start-up); pkg: a Guide package, sent as blades1888.next.xzp.
"""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from xbauto import Xbdm  # noqa: E402


def send(x, path, data):
    x.k.sendall(('sendfile name="%s" length=0x%x\r\n' % (path, len(data))).encode())
    r = x.f.readline().decode("latin-1")
    if not r.startswith("204"):
        raise RuntimeError(r.strip())
    x.k.sendall(data)
    return x.f.readline().decode("latin-1").strip()


def main():
    host, args = sys.argv[1], sys.argv[2:]
    files = []
    if "rd" in args:
        files.append((os.path.join(ROOT, "build", "SlopDash.xex"), r"Usb0:\Apps\RetroDash\RetroDash.xex"))
    if "guide" in args:
        files.append((os.path.join(ROOT, "plugin", "build", "RetroGuide.xex"), r"Usb0:\Apps\RetroDash\RetroGuide.xex"))
    if "pkg" in args:
        files.append((args[args.index("pkg") + 1], r"Usb0:\Apps\RetroDash\Guide\blades1888.next.xzp"))
    x = Xbdm(host)
    for src, dst in files:
        print(dst, send(x, dst, open(src, "rb").read()))
        folder, name = dst.rsplit("\\", 1)
        r, out = x.cmd('dirlist name="%s"' % folder)
        sizes = {l.split('"')[1]: int(l.split("sizelo=")[1].split()[0], 16) for l in out}
        print("  ", name, "OK" if sizes.get(name) == os.path.getsize(src) else "SIZE MISMATCH")
    if "rd" in args and "norestart" not in args:
        print(x.cmd(r'magicboot title="\Device\Mass0\Apps\RetroDash\RetroDash.xex" '
                    r'directory="\Device\Mass0\Apps\RetroDash"')[0])
        time.sleep(3)
        for _ in range(60):
            try:
                y = Xbdm(host)
                if any('name="RetroDash.xex"' in l for l in y.cmd("modules")[1]):
                    print("SlopDash running")
                    return
            except OSError:
                pass
            time.sleep(2)
        print("SlopDash not seen running")


if __name__ == "__main__":
    main()
