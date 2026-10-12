# Original Xbox theme

RetroDash's second theme: the original Xbox dashboard as it was after Xbox Live
arrived (the 5960 era): the green orb on the left, the four pods (Memory,
Music, Xbox Live, Settings) with their bars, and the green wireframe behind.
It's selected in System > Themes like Blades.

## How it's built

The original dashboard isn't 2D art: it's a real-time 3D scene. The orb, the
pods, the bars and the backdrop are meshes with textures, animated by the
dashboard's scene scripts. So this theme doesn't use XUI scenes as Blades does;
it renders those meshes with Direct3D 9 on the 360, at 720p and above.

As with Blades, the art is the user's own and is loaded at runtime. It is
never committed or shipped, and there are no look-alikes.

## What it needs (not found yet)

The dashboard's files from an original Xbox's C: drive, version 5960 (or
another 5xxx with the Xbox Live pod):

- `C:\xboxdash.xbe`, the dashboard program (for its scene layout and strings).
- `C:\xodash\`, its `.xip` archives (meshes `.xm`, textures, scene scripts
  `.xap`): `default.xip`, `mainmenu5.xip`, `memory.xip`, `music.xip`,
  `settings*.xip`, `xboxlive.xip` and the rest.
- `C:\fonts\` and `C:\xbox*.xtf` (its fonts).
- `C:\audio\` (its ambient and menu sounds).

The xemu image in `Assets/hard-disk-image` doesn't have them: its C: holds
only a homebrew placeholder `xboxdash.xbe`. `tools/xboxhdd.py` reads such
images (raw or qcow2, FATX), so the same image with the real dashboard on C:
would do.

## Plan

1. Read the `.xip` archives and the `.xm` meshes and textures on the PC
   (tools/), then in `src/core`.
2. A Direct3D scene: the backdrop, the orb, the pods and bars, and the camera,
   placed as the dashboard's scripts place them.
3. Navigation and the four menus, wired to RetroDash's own features (the games
   library, settings and profiles), offline first, as Blades is.
