"""The importer's screenshots in importer/README.md (docs/images/importer-*.png):
the importer's window driven through its steps with the files as the README
lays them out (Assets\\SlopDash Files: 2.0.1888 from the flash, 2.0.6717 the
system update as it is), a copy of the XeUnshackle mock stick standing in for
the USB stick. The paths shown are swapped for a user's (D:\\SlopDash Files,
E:\\). Run it from a desktop session: python importer/screenshots.py
(the stick is left in %TEMP%\\SlopDashScreenshots\\stick, for a look at it)."""
import ctypes
import ctypes.wintypes as wt
import os
import shutil
import struct
import sys
import tempfile
import zlib

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
OUT = os.path.join(REPO, "docs", "images")
SCRATCH = os.path.join(tempfile.gettempdir(), "SlopDashScreenshots")
sys.path.insert(0, os.path.join(REPO, "importer"))
from slopdash_importer import gui, usb  # noqa: E402

INPUT = os.path.join(REPO, "Assets", "SlopDash Files")
SHOWN_INPUT = "D:\\SlopDash Files"
STICK = os.path.join(SCRATCH, "stick")
shutil.rmtree(STICK, ignore_errors=True)
shutil.copytree(os.path.join(REPO, "ImporterAssets", "sticks", "xeunshackle"), STICK)
os.makedirs(OUT, exist_ok=True)

user32, gdi32, dwm = ctypes.windll.user32, ctypes.windll.gdi32, ctypes.windll.dwmapi


def png(path, w, h, bgra):
    rows = b"".join(b"\0" + bytes(x for i in range(0, w * 4, 4) for x in (r[i + 2], r[i + 1], r[i]))
                    for r in (bgra[y * w * 4:(y + 1) * w * 4] for y in range(h)))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def grab(app, name):
    app.update_idletasks()
    app.update()
    hwnd = int(app.wm_frame(), 16)
    user32.GetWindowRect.argtypes = [wt.HWND, ctypes.c_void_p]
    user32.PrintWindow.argtypes = [wt.HWND, wt.HDC, wt.UINT]
    dwm.DwmGetWindowAttribute.argtypes = [wt.HWND, wt.DWORD, ctypes.c_void_p, wt.DWORD]
    gdi32.SelectObject.argtypes = [wt.HDC, wt.HGDIOBJ]
    gdi32.CreateCompatibleDC.argtypes = [wt.HDC]
    gdi32.CreateCompatibleDC.restype = wt.HDC
    gdi32.CreateCompatibleBitmap.argtypes = [wt.HDC, ctypes.c_int, ctypes.c_int]
    gdi32.CreateCompatibleBitmap.restype = wt.HBITMAP
    user32.GetDC.restype = wt.HDC
    gdi32.GetDIBits.argtypes = [wt.HDC, wt.HBITMAP, wt.UINT, wt.UINT, ctypes.c_void_p, ctypes.c_void_p, wt.UINT]
    gdi32.DeleteObject.argtypes = [wt.HGDIOBJ]
    gdi32.DeleteDC.argtypes = [wt.HDC]
    user32.ReleaseDC.argtypes = [wt.HWND, wt.HDC]
    wr, fr = wt.RECT(), wt.RECT()
    user32.GetWindowRect(hwnd, ctypes.byref(wr))
    hr = dwm.DwmGetWindowAttribute(hwnd, 9, ctypes.byref(fr), ctypes.sizeof(fr))  # extended frame bounds
    if hr != 0 or fr.right <= fr.left:
        fr = wr
    W, H = wr.right - wr.left, wr.bottom - wr.top
    hdc = user32.GetDC(0)
    mem = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, W, H)
    gdi32.SelectObject(mem, bmp)
    user32.PrintWindow(hwnd, mem, 2)                                         # PW_RENDERFULLCONTENT
    x0, y0 = fr.left - wr.left, fr.top - wr.top
    w, h = fr.right - fr.left, fr.bottom - fr.top

    class BIH(ctypes.Structure):
        _fields_ = [("size", wt.DWORD), ("w", wt.LONG), ("h", wt.LONG), ("planes", wt.WORD), ("bpp", wt.WORD),
                    ("comp", wt.DWORD), ("img", wt.DWORD), ("xp", wt.LONG), ("yp", wt.LONG), ("cu", wt.DWORD),
                    ("ci", wt.DWORD)]
    bih = BIH(ctypes.sizeof(BIH), W, -H, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(W * H * 4)
    gdi32.GetDIBits(mem, bmp, 0, H, buf, ctypes.byref(bih), 0)
    raw = buf.raw
    crop = b"".join(raw[(y0 + y) * W * 4 + x0 * 4:(y0 + y) * W * 4 + (x0 + w) * 4] for y in range(h))
    png(os.path.join(OUT, name), w, h, crop)
    gdi32.DeleteObject(bmp)
    gdi32.DeleteDC(mem)
    user32.ReleaseDC(0, hdc)
    print("saved", name, w, h)


def neutral(label):
    t = label.cget("text").replace(INPUT, SHOWN_INPUT).replace(STICK + "\\", "E:\\").replace(STICK, "E:")
    label.config(text=t.replace("/", "\\") if SHOWN_INPUT in t else t)


app = gui.App()
app.attributes("-topmost", True)
app.geometry("+40+40")
app.after(300, lambda: step0())


def step0():
    grab(app, "importer-1-welcome.png")
    app.next()
    # 6717 not added yet: the checklist shows what's missing
    app.sources = [os.path.join(INPUT, "2.0.1888")]
    app.rescan()
    neutral(app.sources_label)
    grab(app, "importer-2-files-missing.png")
    app.sources = [os.path.join(INPUT, s) for s in ("2.0.1888", "2.0.6717")]
    app.rescan()
    neutral(app.sources_label)
    grab(app, "importer-2-files-ready.png")
    usb.removable_drives = lambda: [usb.Drive(STICK + "\\", "XBOX", "FAT32", 14.2e9, 15.5e9)]   # (a root, as "E:\")
    app.next()
    app.drive_var.set("E:  XBOX  (FAT32, 14.2 GB free of 15.5 GB)")
    neutral(app.drive_note)
    grab(app, "importer-3-usb.png")
    app.next()
    wait_build()


def wait_build():
    if str(app.next_btn.cget("state")) != "normal":
        if "Stopped" in app.status.cget("text"):
            print("build failed:", app.status.cget("text"))
            app.destroy()
            return
        app.after(500, wait_build)
        return
    app.log_box.see("end")
    grab(app, "importer-4-build.png")
    app.next()
    grab(app, "importer-5-launch-ini.png")
    app.destroy()


app.mainloop()
