"""Deletes Hdd:\\ProfileBackup on the console (the test profiles moved out of
Hdd:\\Content), and everything in it. Nothing else is touched. Permanent.

    python tools/delete_profile_backup.py <console ip>
"""
import re
import sys

from xbauto import Xbdm

ROOT = r"Hdd:\ProfileBackup"


def remove(x, path):
    r, lines = x.cmd('dirlist name="%s"' % path)
    for l in lines if isinstance(lines, list) else []:
        m = re.search(r'name="([^"]+)"', l)
        if not m:
            continue
        child = path + "\\" + m.group(1)
        if l.rstrip().endswith("directory"):
            remove(x, child)
        else:
            print(child, x.cmd('delete name="%s"' % child)[0])
    print(path, x.cmd('delete name="%s" dir' % path)[0])


if __name__ == "__main__":
    remove(Xbdm(sys.argv[1]), ROOT)
