# The channel strip (Moby / Rome): working notes

The strip agent's memory: what 9199's dash.xex (load address 92000000) does, read
function by function, so a later session can carry on. Addresses are 9199's.
Nothing here is copied from the files; it describes the code.

## How it was read
- Image: `tools/xexres.py` `xex_image`, section raw offsets set to their
  addresses, then the XDK's `dumpbin -disasm -section:.text`.
- XUI API names: 9199's XUI is the XDK's xuirun with other scheduling. Names
  come from matching instruction multisets against `xuirun.lib`
  (`dumpbin -disasm`), then by the element field each wrapper reads
  (XuiElement: +C width, +10 height, +14 opacity, +18 first child,
  +1C last child, +20 next, +24 prev, +28 parent, +2C position, +38 scale,
  +44 rotation, +54 pivot).

| Address | Name |
|---|---|
| 92189920 / 998 / A88 / B00 | XuiElementGetParent / FirstChild / Next / Prev |
| 92189888, 92189B78 | XuiElementAddChild, InsertChild |
| 92189C68 / CB8 | XuiElementGet / SetPosition |
| 92189DA8, DF8, EE8 | XuiElementSetScale, SetRotation, SetPivot |
| 92189E48 / E98 | XuiElementGet / SetOpacity |
| 922DF968 | XuiElementSetShow (XM_SET_SHOWSTATE) |
| 92270ED8 | XuiControlSetEnable |
| 92189FE8 | XuiElementGetChildById |
| 9218CC30, 92291128 | XuiElementSetBounds, GetBounds |
| 9218F518 | XuiSceneCreate |
| 92193ED8 / F98 | XuiSetTimer / KillTimer |
| 9217FBF8 | XuiSendMessage |
| 92178E30 | XuiObjectFromHandle |
| 921794C0 | the instance of class r4 in an object's chain |
| 9218A698 / 6F0, 9218CD98 | XuiVariable float (+14) / integer (+18), vector (+8) |
| 9218AA90 / AE0 | XuiTextElementSetText / GetText |
| 922CF0E0 | XuiControlSetText |
| 9218A4F8, 9218A558, 9218A450 | XuiElementPlayTimeline, FindNamedFrame, GetTimeline |
| 924DC488, 924DC148, 924DBB58 | D3DXQuaternionRotationYawPitchRoll, D3DXMatrixRotationY, D3DXVec3TransformCoord |
| 924AB0D8 | fmod |
| 92740994 / 984 | Enter / LeaveCriticalSection |

## Classes (registered 92489730: all eight)
| Class | Base | Registered | Create | Instance |
|---|---|---|---|---|
| VariablesScene | XuiScene | 92489270 | 92488E40 | 188 bytes, vtable 920B0470, proc 92488DD8 |
| AuraScene | XuiPerspectiveScene | 92489308 | | |
| AuraControl | XuiElement | 924893A0 | | |
| LegendScene | XuiScene | 92489438 | | |
| MobyRootScene | XuiPerspectiveScene | 924894D0 | 92489070 | 188, ctor 9248BAD8, vtable 920B0F40, proc 9248EDD8 |
| MobyChannelScene | XuiScene | 92489568 | 924890F0 | |
| RomeRootScene | XuiPerspectiveScene | 92489600 | | |
| LegacyControl | XuiControl | 92489698 | | |

All share the object proc 9213D298, which calls the instance's vtable[0]
(the CXuiElementImplBase pattern: instance +0 vtable, +4 the handle).

## VariablesScene (proc 92488DD8)
XM_INIT (92488D48): finds SceneTransitions (+B4) and 43 children by id from
the table at 927F7108, into +8..+B0:
+8 SceneTransitions/TransitionScene, +C .../TransitionSubElements,
+10 .../TransitionChannel, +14 .../TransitionPanel, +18 MobyDefaultSpacing,
+1C MobyFoldSpeed, +20 MobyFoldNextRange, +24 MobyUnfoldSpeed,
+28 MobyUnfoldEaseRange, +2C MobyUnfoldNextRange, +30 MobyUnfoldMinSpeed,
+34 MobyFrontPosition, +38 MobyBackPosition, +3C MobyVisiblePanelDistance,
+40 MobyVisiblePanelDistanceSD, +44/48/4C MobyChannelInput Acceleration /
Deceleration / MaxVelocity, +50/54/58 MobyPanelInput..., +5C-+90 the Rome
set (DefaultSpacing, FoldSpeed, FoldNextRange, UnfoldSpeed, UnfoldEaseRange,
UnfoldNextRange, UnfoldMinSpeed, FrontPosition, BackPosition,
VisiblePanelDistance, ...SD, InputAcceleration, InputDeceleration,
InputMaxVelocity), +94-+B0 SoundButtonBack, SoundButtonSelect,
SoundChannelUp, SoundChannelDown, SoundPanelLeft, SoundPanelRight,
SoundPanelFold, SoundPanelUnfold.
XM_TIMELINE_START (20) on SceneTransitions sets +B8 = 1; XM_TIMELINE_END
(15) clears it.

## The scroller (40 bytes; channels, and each channel's panels)
+0 pos, +4 velocity, +8 target, +C accel (60), +10 decel (100),
+14 max velocity (10) (Init 92487F48), +18 max index (float), +1C direction
(target > pos when last set), +20 wrap, +24 moving.
- 92487F98 SetRange(n, wrap): max = max(n,0); target clamped to max.
- 92487FD8 SetParams(accel, decel, maxvel). 92487FE8 IsSettled: pos == target.
- 92488008 Jump(p): pos = p, vel = 0. 92488020 Offset(d): pos and target
  += d, clamped to [0, max].
- 92488098 SetTarget(t): dir = t > target; wrap: t into [0, max+1); else
  clamp [0, max]; moving = 1.
- 92488158 / 924881E0: pos and target in one unwrapped space (wrap only).
- 92488730 Next: if target - pos < 1: target + 1 (wrap or clamp), dir set.
- 924887B8 Prev: if target - pos > -1: target - 1 (wrap or clamp).
- 92488850 Update(dt): if moving, dt and max velocity x 1.75 (920687C0).
  If target != pos and |target-pos| / |v| > |v| / decel: accelerate toward
  target by accel*dt, clamped to +-maxvel; else decelerate to 0 by decel*dt.
  pos += v*dt; on crossing the target or v == 0: pos = target, v = 0,
  moving = 0. Wrap: pos >= max+1 -> pos - (max+1).

## MobyRootScene instance (188 bytes, ctor 9248BAD8)
+4 handle, +8 AnchorLayer, +C ChannelLayer, +10 PanelLayer,
+14 channels {ptr, ?, count +1C, capacity +20} (204-byte records),
+24 MobyChannelScene (scene handle), +28 Variables scene handle,
+2C VariablesScene instance (XuiObjectFromHandle of +28), +30 legend
state (9248B2C8), +50 current channel index?, +5C channel scroller,
+9C float, +A0 critical section.

Channel record (204 = CC; init 9248BA10, copy 9248D9A0):
+0 id, +4 STEP (float; default Variables.MobyDefaultSpacing), +8 PAGELENTH
(int, -1), +C PAGELENTHSD (int, -1), +10 TITLE wchar[64], +90 INDEX
("TRUE" -> 1; default 1), +94 panels {ptr, ?, count +9C, capacity +A0}
(2020-byte records), +A4 the channel's panel scroller.

Panel record (2020 = 7E4; init/copy 9248B0F8):
+0 id, +4 handle (shown/hidden), +C handle (9248CDE8 returns it), +14...,
strings at +414 [32], +454 [128], +554 [32], +594 [128], +694 [32],
+6D4 [128] (ATEXT/ACOMMAND, XTEXT/XCOMMAND, YTEXT/YCOMMAND?), +7D4 = 1,
+7D8 = 1, +7DC = 0, +7E0 float 0.

Attribute strings (92487B58 GetAttr(str, key, out, len)): "KEY?value|KEY?value";
a key matches at the start or after a bar; the value runs from one character
after the key to the next bar. Returns 0 if absent or too long.

### Public methods (locked by +A0; called from epix, 922C..922E)
| Wrapper | Does |
|---|---|
| 9248CC18(id) | channel index of id, or -1 |
| 9248CC88(i) | channel id at i |
| 9248CCE8(i) | panel count of channel i |
| 9248CD48(ci, id) -> 9248BBC0 | panel index of id |
| 9248CD98(ci, pi) -> 9248BC18 | panel id |
| 9248CDE8(ci, pi) -> 9248BC68 | panel +C |
| 9248CE38(ci, pi, ?, ?) -> 9248BCB8 | a panel's string by key (ATEXT...) |
| 9248CE90 -> 9248BEB0 | |
| 9248E980 -> 9248DA40 | add a panel (attributes; loads PanelScene.xur) |
| 9248E9E8 -> 9248DFE8, 9248EA38 -> 9248E198, 9248EA78 -> 9248E1F8, 9248EAD0 -> 9248E390 | |
| 9248EE90 -> 9248EB28, 9248EED8 -> 9248ECF0 | |
| 9248F280 -> 9248F030 | add a channel (id, attributes, position; 0xFFFF appends) |
| 9248B380, 9248B3C0 | |

9248F030 AddChannel(id, attrs, pos): reads TITLE[64], STEP (float, else
MobyDefaultSpacing), PAGELENTH, PAGELENTHSD (ints, else -1), INDEX
(== "TRUE"). If pos is the current channel (+50), hides (SetShow 0) each of
its panels' +4 and +C. Appends (pos 0xFFFF) or inserts at pos; channel
scroller range = count-1, wrap 1; then 9248C8A0.

### XM_ handlers (9248EDD8)
INIT 9248E4C0, DESTROY 9248ED38, KEYDOWN 9248BF20, KEYUP 9248ABB8,
TIMER 9248E5F8, TRANSITION_START 9248B400, TRANSITION_END (handled),
TRANSITION_INTERRUPT 9248E8A8, GET_DISCARD_FLAGS (0, handled).

XM_INIT (9248E4C0): SetBounds(1280, 720); finds AnchorLayer, ChannelLayer,
PanelLayer; XuiSceneCreate controlpack://MobyChannelScene.xur (+24) and
controlpack://Variables.xur (+28); +2C = instance of +28; the channel scene
goes in before ChannelLayer's previous sibling... (InsertChild with
GetPrev(ChannelLayer)) if there is a ChannelLayer, else AddChild;
9248C8A0(0); 9248CED8(0); 9248B2C8(+30); SetTimer(9001, 1).

## MobyChannelScene instance
+4 handle; +8..+24 handles Queue\Next6, Next5, Next4, Next3, Next2, Next1,
Current, Prev1 (k = 0..7); +28..+44 flags per k (first channel marker);
+48 Current's y; +4C Description; +50 Queue\Marker1; +54 Queue\Marker2
(Init 9248B8D0).
- 9248AF00 Clear: the eight texts "" and flags 0.
- 9248AE00 SetName(i, cur, count, title): d = i - cur (mod count); k = 6 - d
  (d >= 6 -> 0); text k = title; flag k = (count > 1 && i == 0); if d ==
  count-1 also Prev1 (k 7).
- 9248B548 Layout(frac): table of (y, scale, opacity) e0..e9:
  (-140,.35,0) x3, (-120,.4,.1), (-95,.45,.2), (-70,.55,.35), (-40,.75,.5),
  (0,1,1), (40,.75,0) x2 (constants in code, 9248B5B4-9248B680). Item k
  goes from e[k+1] toward e[k] (frac >= 0) or e[k+2] (frac < 0) by |frac|;
  y + Current's y; position (0,y,0), scale (s,s,1), opacity. Markers start
  at opacity 0; up to two flagged items put Marker1/2 at the same place,
  scale (-s,s,1).
- 9248B7A8 Fold(f): a = f (f<0: f+1 and an offset of -pi/2); per item i:
  a_i = 1.3pi*a - i*pi/10, clamped [0, pi/2] (0 when f == 0); FoldElement
  (a_i + offset). Marker opacities x (1-|f|); Description opacity 1-|f|.
- 92488480 FoldElement(h, angle): opacity x (1 - min(|a|*2/pi, 1));
  rotation yaw a; position moved by R(a)*(-v) + v, v = (-128,0,0) for a>=0,
  (0,0,128) for a<0.

9248C8A0 UpdateChannelScene: if the channel scene exists and there are
channels: cur = (int)pos (+1 if moving and not dir); Clear; SetName for
each channel; frac = 0 if settled, else -fmod(pos,1) (dir) or
1-fmod(pos,1); Layout(frac); Fold(Variables.TransitionChannel float).

## Read since (and built in src/theme/nxe/nxe_strip.cpp)
- 9248CED8 LayoutPanels(dt), 9248BF20 KeyDown, 9248ABB8 KeyUp, 9248E5F8
  Timer (9001 every frame, dt = min(ms, 50) * 0.001; 9002 interrupts the
  transitions after a scene transition state ends), 9248C780 PendingAction,
  9248ACB8 SetState, 9248B400 / 9248E8A8 transitions, 9248AD48
  SubOpacity, 9248DA40 AddPanel, 9248DFE8 RemovePanel, 9248E198,
  9248E1F8 ReplacePanelScene, 9248E390 GoTo, 9248EB28 RemoveChannel,
  9248ECF0, 9248ED38 Destroy, 9248BCB8 SetPanelText, 9248BEB0 GetCurrent,
  9248B380 / 9248B3C0 the two handlers (+88/+8C, +90/+94), 9248B220
  PlaySound (vars +94 + 4n), 92488668 PlaceShadow, 92188FF8 key map.
- Panel record: +4 PanelScene, +8 its "Panel", +C the slot scene, +10
  ReflectedItems / NonReflectedItems, +14 TITLE[512], +414 ATEXT,
  +454 ACOMMAND, +554 XTEXT, +594 XCOMMAND, +694 YTEXT, +6D4 YCOMMAND,
  +7D4 REFLECT, +7D8 SHADOW, +7DC EXTERNAL, +7E0 fold (0..1).
- MobyRootScene: +30..+3C legend_a/b/x/y, +50 channel, +54 panel, +58 the
  panel GoTo waits for, +84 held directions, +98 state (1 channels moving,
  2 panels moving, 3 GoTo, 6-9 scene transition to / from / back to / back
  from), +9C 0 on each state change.
- The host (92489B30 -> 9279F63C, vtable 9200251C): vtbl[0] the device, whose
  width is 960 when XGetVideoMode isn't wide screen (9213F2E8) = "narrow";
  vtbl[1C] / [20] common strings 2 and 27 (table 9280A084, through
  vtbl[14] 92140430 -> XuiLookupStringTableByIndex): the B legend text and
  the panel index format. Taken from the caller (MobySetHostStrings).
- Adaptations to the XDK's XUI (the only ones): the timer's elapsed time is
  counted with GetTickCount (9199's message carries it at +4); XuiVariable
  values are read from the stand-in's stored properties.

## Open
- Whether XUI's timelines animate the XuiVariable stand-in's properties (the
  stand-in's property definitions have no flags). If the strip doesn't move
  or fold on the console, check this first: the Moby* variables would read 0.
- LegendScene (92489438; 4244-byte instance, ctor 9248AA18, code
  92489868-9248AB38): not read yet.
- RomeRootScene (9248F030.. 92491400, the Rome twin of each Moby function)
  and AuraScene / AuraControl / LegacyControl: not read.
- PanelScene.xur draws its reflection through XuiTextureSurface / XuiShader
  (the fx area).

## Where to carry on
1. Console test of nxe.test=strip (see the agent's report): fix what it shows.
2. LegendScene. Ctor 9248AA18 (4244 bytes, vtable 920B0C18): +8 = 1; three
   records of 532 bytes from +C (+0, +4, +8 ints, +C and +10C strings,
   +20C / +210 floats), three of 520 from +864; strings of 128 at +118 (x4,
   step 532) and +96C (x4, step 520) set empty; +85C, +1084, +108C hold
   state functions (9248A960, 9248A790, 9248A790) that 92489868 (its update)
   calls with dt until they stop changing. Functions 92489868-9248AB38;
   strings Label_Head / HeadR / HeadSL / HeadSR, legend_a..y, AButton...
   YButton, LTitle / RTitle / SLTitle / SRTitle, Show / Hide (+End), Press.
   Who calls it (DashBkgnd's start-up, 92143518) is the epix area's.
3. RomeRootScene (9248F9A0 ctor; 9248FA68 keys, 9248FCE0 layout,
   92490738 add panel, 92490E70 init with ColumnLayer / OverlayLayer /
   RomeOverlayScene.xur): Moby's twin, using the Rome* variables.
4. The scratch tools (fn.py: pdata-bounded functions, lis/addi annotation,
   names) were in the session scratchpad, which another session cleared;
   they're quick to remake from the method above.
