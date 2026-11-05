"""Drives SlopDash and its Guide on the console without a controller, for testing.

    python tools/xbauto.py <console ip> <step> [<step>...]

Steps:
    rd:<KEY>        press KEY in SlopDash (A B X Y UP DOWN LEFT RIGHT LB RB LT RT LS RS START BACK)
    guide:<KEY>     press KEY in the console's Guide while it's open (SlopGuide 0.35:
                    its message filter presses it; dropped after 3 s if the Guide isn't open)
    signin          open the console's Sign In (SlopGuide: XamShowSigninUI)
    frame:<N>       hold the blades' scene on its animation frame N (SlopDash)
    guideopen       open the console's Guide (SlopDash: XamShowGuideUI)
    xbox            press the Xbox (Guide) button (SlopDash: XamInputSendXenonButtonPress)
    createprofile   open the console's Create Profile
    wait:<seconds>  wait
    shot:<file.png> screenshot (tools/xbshot.py)
    rdlog[:<n>]     SlopDash's log, last n lines (default 20)
    guidelog[:<n>]  SlopGuide's in-memory log, last n lines
    beat            whether SlopGuide's automation thread is turning (its heartbeat)

How: SlopDash (src/platform/main.cpp g_autoKey) and SlopGuide
(plugin/Guide1888.inc g_guideKey) each read a word that this writes over XBDM
(setmem): a key code is pressed and released, then the word is cleared. Their
addresses come from the builds' map files and the modules' load addresses.
The console's own Guide button can't be pressed this way.
"""
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import xbshot  # noqa: E402

KEYS = {"A": 0x5800, "B": 0x5801, "X": 0x5802, "Y": 0x5803, "RB": 0x5804, "LB": 0x5805, "UP": 0x5810,
        "DOWN": 0x5811, "LEFT": 0x5812, "RIGHT": 0x5813, "START": 0x5814, "BACK": 0x5815,
        "LT": 0x5806, "RT": 0x5807, "LS": 0x5816, "RS": 0x5817}


class Xbdm:
    def __init__(self, host):
        import socket
        self.k = socket.create_connection((host, 730), timeout=20)
        self.f = self.k.makefile("rb")
        self.f.readline()

    def cmd(self, c):
        self.k.sendall((c + "\r\n").encode())
        r = self.f.readline().decode("latin-1").rstrip("\r\n")
        out = []
        if r.startswith("202"):
            while True:
                line = self.f.readline().decode("latin-1").rstrip("\r\n")
                if line == ".":
                    break
                out.append(line)
        return r, out

    def get(self, path):
        self.k.sendall(('getfile name="%s"\r\n' % path).encode())
        r = self.f.readline().decode("latin-1")
        if not r.startswith("203"):
            raise RuntimeError(r.strip())
        n = int.from_bytes(self.f.read(4), "little")
        return self.f.read(n)

    def module_base(self, name):
        r, out = self.cmd("modules")
        for line in out:
            if 'name="%s"' % name in line:
                return int(re.search(r"base=(0x[0-9a-fA-F]+)", line).group(1), 16)
        raise RuntimeError("%s isn't loaded" % name)

    def setword(self, addr, value):
        return self.cmd("setmem addr=0x%08X data=%08X" % (addr, value))

    def getword(self, addr):
        r, out = self.cmd("getmem addr=0x%08X length=4" % addr)
        return int("".join(out).strip().replace("?", "0"), 16)

    def getmem(self, addr, size):
        data = b""
        for at in range(addr, addr + size, 0x400):
            r, out = self.cmd("getmem addr=0x%08X length=0x400" % at)
            data += bytes.fromhex("".join(line.strip().replace("?", "0") for line in out))
        return data


def map_symbol(mapfile, symbol):
    """The symbol's address in the build, and the build's preferred load address."""
    text = open(mapfile, encoding="latin-1").read()
    pref = int(re.search(r"Preferred load address is ([0-9a-fA-F]+)", text).group(1), 16)
    m = re.search(r"\s%s\s+([0-9a-fA-F]{8})\s" % re.escape(symbol), text)
    if not m:
        raise RuntimeError("%s not in %s" % (symbol, mapfile))
    return int(m.group(1), 16), pref


def address(x, module, mapfile, symbol):
    at, pref = map_symbol(mapfile, symbol)
    return x.module_base(module) + (at - pref)


def press(x, addr, key, wait=3.0):
    vk = KEYS[key.upper()]
    x.setword(addr, vk)
    for _ in range(int(wait / 0.03)):       # until it has been taken (or the wait)
        time.sleep(0.03)
        if x.getword(addr) == 0:
            return True
    x.setword(addr, 0)                      # (never left to be pressed later, unseen)
    print("  %s: not taken (cleared)" % key)
    return False


def main():
    host, steps = sys.argv[1], sys.argv[2:]
    x = Xbdm(host)
    rd = address(x, "SlopDash.xex", os.path.join(ROOT, "build", "SlopDash.map"), "?g_autoKey@@3KC")
    # The Guide's keys go through SlopGuide (0.32 on: Guide1888.inc g_guideKey, a
    # xam task made from its own thread). SlopDash's own never ran and is gone.
    gd = address(x, "SlopGuide.xex", os.path.join(ROOT, "plugin", "build", "SlopGuide.map"),
                 "?g_guideKey@g1888@@3KC")
    for step in steps:
        name, _, arg = step.partition(":")
        print(step)
        if name == "rd":
            press(x, rd, arg)
        elif name == "guide":
            press(x, gd, arg, 6.5)              # SlopGuide takes it at the Guide's next timer (up to 6 s)
        elif name == "frame":
            # Hold the blades on one frame of their animation (main.cpp g_showFrame).
            fa = address(x, "SlopDash.xex", os.path.join(ROOT, "build", "SlopDash.map"), "?g_showFrame@@3KC")
            x.setword(fa, int(arg) + 1)
            for _ in range(100):
                time.sleep(0.03)
                if x.getword(fa) == 0:
                    break
        elif name == "guideopen":
            x.setword(rd, 0xF003)
        elif name == "xbox":
            x.setword(rd, 0xF004)
        elif name == "switchprofile":
            x.setword(rd, 0xF005)
        elif name == "probe":
            x.setword(rd, 0xF006 + int(arg or 0))
        elif name == "storeprobe":
            x.setword(rd, 0xF009)
        elif name == "signin":
            x.setword(gd, 0xF001)
        elif name == "beat":
            ba = address(x, "SlopGuide.xex", os.path.join(ROOT, "plugin", "build", "SlopGuide.map"),
                         "?g_autoBeat@g1888@@3KC")
            first = x.getword(ba)
            time.sleep(0.5)
            print("  SlopGuide automation: %s" % ("turning" if x.getword(ba) != first else "STOPPED"))
        elif name == "createprofile":
            x.setword(gd, 0xF002)
        elif name == "wait":
            time.sleep(float(arg))
        elif name == "shot":
            line, info, buf = xbshot.grab(host)
            xbshot.save(arg, info, buf)
            print("  " + arg)
        elif name == "rdlog":
            # SlopDash's in-memory ring (src/platform/log.cpp): the file is held open.
            mapf = os.path.join(ROOT, "build", "SlopDash.map")
            ring = address(x, "SlopDash.xex", mapf, "?g_logRing@@3PADA")
            pos = x.getword(address(x, "SlopDash.xex", mapf, "?g_logRingPos@@3KC"))
            n = 16384
            raw = x.getmem(ring, n)
            data = raw[pos % n:] + raw[:pos % n] if pos >= n else raw[:pos]
            lines = data.decode("latin-1").splitlines()
            print("\n".join("  " + l for l in lines[-int(arg or 20):]))
        elif name == "guidelog":
            at = address(x, "SlopGuide.xex", os.path.join(ROOT, "plugin", "build", "SlopGuide.map"),
                         "?g_log@@3PADA")
            # As much as SlopGuide has written (g_logLen; 32 KB from 0.36).
            n = x.getword(address(x, "SlopGuide.xex", os.path.join(ROOT, "plugin", "build", "SlopGuide.map"),
                                  "?g_logLen@@3JC"))
            n = max(0, min(n, 32768))
            data = x.getmem(at, (n + 0x3ff) & ~0x3ff)[:n].decode("latin-1").splitlines()
            print("\n".join("  " + l for l in data[-int(arg or 20):]))
        else:
            print("  unknown step")


if __name__ == "__main__":
    main()
