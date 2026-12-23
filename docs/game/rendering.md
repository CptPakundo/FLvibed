# Rendering: the render chain, the interface art's draw calls, hit effects

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *The interface art's draw calls*: Back buffer · A static control's model · Transforms · Meshes · Textures · States at the art draws · Material animation · One material library for the session, and its deletions... · Pixels
- *The render chain under the interface*: The layers · Facts the drawer needs · rp8's ini overrides · Stage-0 mip filter is re-asked every frame · Filters · UiRender 0x59E300's own states · dxwrapper 1.9 leaves MAG alone · Light indices are not 0-7 · Materials of the interface · Text, seen on the device · Rich text's tiles, seen on the device · Not the driver's per-program profile · HUD 2's draws are supersampled in the game too · The game against itself, and the bench against itself · The game's floats run at the x87's 24-bit precision · The texture matrices are device state the game leaves... · The Direct3D 9 device under the chain, read in the game · MULTISAMPLEANTIALIAS as logged is the device's · The HD darkening is the card's resolve, decided by the... · Material animation time · HD Edition's interface plugins · FLSharp 0.8.0 · HudStatus 1.0.0.0 · HudWeaponGroups 1.0.0.0
- *How the interface is drawn: the pieces the bench's...*

## The interface art's draw calls
*Measured 22 Nov 2026, HDE 0.7.1, instance 21; bench unit C1, bench C1.*
Read with the test DLL's reference capture (`tools\test\mptest\flmptest_classicref.h`: every Direct3D 8 draw call of the UI pass
0x59E300 with the device's states, over a flat backdrop, at 1280x800, 1920x1080, 3840x2160) and matched draw for draw by
`flbench classic draw` (the native builder: the level-2 check). Holds for NNBackground (`HUD_nnbox5.cmp`), ManeuverFrame
(`HUD_maneuverbox6.cmp`) and ManeuverTab (`CITY_maneuvertab1.cmp`) in flight, classic HUD.
- **Back buffer:** X8R8G8B8, 8x multisampling, quality 0 (dxwrapper `AntiAliasing = 1`; its log "Setting MultiSample 8
  Quality 0"). The capture reads it at the cursor pass's entry, so before ReShade's effects.
- **A static control's model:** the mesh holder at +0x80 (its engine instance at +0x84, B1's "art"), loaded through
  0x59EC80. One draw per mesh in order; parts root first, then down `Cons\Fix` (HDE's hud_shipinfo / hud_target:
  not Index; rule unread); `.*OcOt` not reordered.
- **Transforms:** WORLD = the control's +0xA8 position with z negated (identity orientation in these records; parts'
  `Cons\Fix` identity), VIEW identity, PROJECTION P00 = 1 / tan(angle), P11 = P00 x W / H, P22 = 1000 / 999.9, P32 = -0.10001,
  where angle = jflp's fit of `cameras.ini [WinCamera] fovx` x 0.5 (`jflp.c` calc_fovx; equal to the float at every size).
- **Meshes:** DrawIndexedPrimitive with base vertex = the VMeshRef's StartVertex, minimum index = the mesh's StartVertex,
  start index = the running sum of the VMeshData's earlier meshes' index counts; the stored indices count from the mesh's
  own StartVertex (the index buffer adds it).
- **Textures:** a 32-bit TGA is uploaded as A8R8G8B8 with its rows as stored (a bottom-up file stays bottom-up); a `MIPS`
  DDS as DXT1 with its stored levels. `Dt_flags`: bits 0-1 U address, 2-3 V address (each set as value + 1: 0x40 WRAP,
  0x4A CLAMP), bits 4-7 the coordinate set + 4 (decomp `Material.cpp` 1355-1367, matched).
- **States at the art draws:** LIGHTING 1, AMBIENT white, COLORVERTEX 0, ZENABLE 0, ZWRITE 1, ZFUNC ALWAYS, CULL NONE,
  ALPHATEST 1 GREATER 0, blend SRCALPHA / INVSRCALPHA for `DcDtOcOt` and off for `DcDt`, stage 0 MODULATE(texture, diffuse)
  for colour and alpha, stage 1 off; the material: diffuse = Dc (white) with alpha Oc, ambient = Dc. Filters as read through
  the device: MIN / MAG ANISOTROPIC, MAXANISOTROPY 16, MIP POINT on stage 0 (docs\game\rendering.md has why).
- **Material animation:** the stage-0 texture transform is FillUvMatrix's matrix transposed, TEXTURETRANSFORMFLAGS COUNT2;
  a model's scanline and edge pulse share one clock (equal phase in every capture).
- **One material library for the session, and its deletions decide** (Shading.dll, 22 Nov 2026). Keyed by GetCRC32 of
  the name (lower case, DACOM.dll 0x65B4380). load_library 0x6ECC890 (its hook: tools\test\mptest\flmptest_classicref.h)
  looks each name up (0x6ECC4E0): a name held keeps its definition and only joins the new group (count + 1); a new name is made with
  count 1 (+ 1 with a group). DeleteGroup 0x6ECCCF0 (stdcall(this, group), ret 8; the next slot) lowers each member by one
  while above 1 and, at 1 or below, lowers it once more and erases it (so a name made with a group goes with its last group;
  group 0 erases every name held once). So the definition a model draws with is the first one **still held** when it loads.
  Seen: in a space load the NavBar (0x43DC40) loads `CITY_maneuvertab3.cmp` (makes
  `Material #21` -> `edgecolor.tgaglowedge5.tga`), its group is deleted with the NavBar before the HUD is built (the name
  erased), then the HUD's maneuver build 0x4D7B50 loads `HUD_maneuverbox9.cmp` (makes it again -> `edgecolor.tgaglowedge8.tga`)
  and `CITY_maneuvertab1.cmp`, whose own glowedge5 definition only joins: ManeuverTab draws with glowedge8. A capture's
  `library.txt` logs every load and deletion.
- **One animation library; a material takes its name's animation at each verify of its group:** `hud_target.cmp`'s
  animates `hud_shipinfo.cmp`'s view frames.
- **Pixels:** the bench replaying these very calls through the install's own Direct3D 8 chain (its d3d8.dll, dxwrapper.dll
  and dxwrapper.ini, loaded by the bench; `tools\bench\classic\drawer8.cpp`) gives the game's frame; a plain Direct3D 9
  device with C1's wrapper table did not, because dxwrapper's `AntiAliasing` does more than 8x multisampling: where the card
  answers `CheckDeviceFormat(..., 'SSAA')` (dxwrapper 1.3.7700.25 file 0xBA90, VA 0x1000C690) it sets
  `D3DRS_ADAPTIVETESS_Y = 'SSAA'` at each BeginScene, after its `MULTISAMPLEANTIALIAS TRUE` (file 0x1A2B5, VA 0x1001AEB5; the
  only setter: bench unit C6, correcting this entry's first VAs): NVIDIA's transparency supersampling, so every alpha-tested
  draw (all the interface art: rp8's ALPHATEST GREATER 0) is shaded per sample (and on this card HUD 2's, alpha test off: C6c). The same calls drawn twice on this card differ in
  85-1312 pixels (max 5-9), on edges: the card's own run-to-run spread.

## The render chain under the interface (rp8, Shading, the wrappers, the HUD plugins)

What turns the game's state calls into what the card draws, for the interface pass, on HDE 0.7.1 (the test install)
unless stated. Read 22 Nov 2026 in the disassembler (rp8.dll, Shading.dll, FLMaterials.dll, Freelancer.exe, FLSharp,
HudStatus, HudWeaponGroups imported into the FLvibed Ghidra project), Freelancer-Decomp (70a0981) and the wrappers'
sources. `[code]` = read in the binary, not seen on a device; none of this was captured in game yet. The full table
with every address is in the development history (an audit note on the render chain).

### The layers
| Layer | What it does | Source |
|---|---|---|
| Freelancer.exe | asks the pipeline: vt+0xF0 SetRenderState, +0xF4 Get, +0xF8 SetTextureStageState, +0xFC Get, +0x108 SetTextureStageTexture; D3D8 ids | decomp `include\render\IRenderPipeline.h:184-200` `[code]` |
| rp8.dll | render states deferred to the next draw and sent only when changed (0x6D0FA68 -> 0x6D2BA9A); stage states sent at once unless cached equal (0x6D0FBCF -> device vt+0xFC). Defaults at create_buffers: render states from `dacom.ini` `[RenderPipeline]` or table 0x6D176E0; stage states from table 0x6D19C30 only (not the ini) | decomp `RP8\RP8.cpp:1846-1897, 2381-2440, 2643-2700` `[code]` |
| d3d8to9 (in dxwrapper 1.3.7700.25) | stage filter / address states -> D3D9 sampler states, one to one | `crosire/d3d8to9@43423ac` d3d8to9_device.cpp:955-984 `[community]` |
| dxwrapper (`[d3d9] AnisotropicFiltering = 1, AntiAliasing = 1`) | MIN / MAG LINEAR -> ANISOTROPIC at the card's maximum (16x here); MAXANISOTROPY replaced by that maximum; MIP untouched; any MIN / MAG POINT switches MSAA off on the device, any other value back on; MSAA forced on at SetRenderState and BeginScene (8x here); **at each BeginScene, after its MSAA TRUE, `D3DRS_ADAPTIVETESS_Y = 'SSAA'` (NVIDIA transparency supersampling) where the card answered `CheckDeviceFormat(..., 'SSAA')`** (file 0xBA90 the query, VA 0x1000C690; file 0x1A2B5, VA 0x1001AEB5, inside the function that calls the real BeginScene, vt+0xA4, and logs `m_IDirect3DDevice9Ex::BeginScene`: the only two `'SSAA'` immediates in the code; SetRenderState's and the sampler path's MSAA TRUE do not set it; read 22 Nov 2026, bench unit C6, correcting bench unit C1 VAs). On this card it is in effect for HUD 2's draws too, alpha test off (matched in pixels: bench unit C1) | `elishacloud/dxwrapper@8f78319` d3d9\IDirect3DDevice9Ex.cpp:707-725, 1555-1585, 2288-2334; `EXE\dxwrapper-freelancer.log` `[community, data]` |
| ReShade 6.5.1 (`d3d9.dll`) | post effects on the finished frame | `EXE\ReShade.log` `[data]` |

### Facts the drawer needs
- **rp8's ini overrides** (`EXE\dacom.ini:86-90`): ALPHATESTENABLE 0 -> 1, ALPHAFUNC ALWAYS -> GREATER, ALPHAREF 0,
  ZFUNC LESS -> LESSEQUAL. The interface path never sets alpha test (the cursor turns it off for itself), so text and
  art lose every pixel of alpha 0. `NoAlphaTest` / `NoTriLinear` in `FLConfigDatabase.txt` hit only Rush / Savage cards.
- **Stage-0 mip filter is re-asked every frame:** 0x424F30 (the frame's BeginScene check) sets TSS(0, MIPFILTER,
  [0x610860]) at 0x42506F and DITHERENABLE = (16-bit && [0x61085C]). [0x610860] = 1 (POINT) in 0.7.1; its only writer
  0x4246D0 writes 1. So HDE 0.7.1's rp8 edit (file 0x1A4FE, MIPFILTER default POINT -> LINEAR, commit ed766ac) reaches
  stages 1-7 only. Upstream HDE (d3ecc29, 31 Oct 2026) also patches exe 0x4246D6 and 0x610860 to 2
  (`FLDOCS\BinaryEdits.patch:54, 115`): linear there. `[code, data]`
- **Filters:** no material sets MIN / MAG / MIP (byte scan of Shading, FLMaterials, rendcomp, Alchemy, THORN, Deformable2
  and the three plugins); rp8's default LINEAR stands, which dxwrapper turns anisotropic. Only the exe sets point: the
  text pass 0x417F10 (flag [0x6105B5] = 1, read only), the IME overlay 0x563AF0 (always), the big-image tiles 0x404965
  ([0x6101EC]); each restores the saved value after. Under dxwrapper those passes draw without MSAA. `[code]`
- **UiRender 0x59E300's own states:** 0x421ED0 is the client's glDisable emulation (cmn\OpenGL.cpp; FLvibed's
  `RenderZRestore` names only its 0xB71 case): GL_LIGHTING = a flag only, GL_TEXTURE_2D = texture 0 unbound,
  GL_CULL_FACE = CULLMODE NONE, GL_DEPTH_TEST = ZENABLE 0, GL_FOG = the seven fog states 0; then AMBIENT 0xFFFFFFFF,
  DITHERENABLE 0, lights cleared (0x4101E0). The materials turn LIGHTING on, so the art's colour is emissive + the
  material's ambient. `[code]`
- **dxwrapper 1.9 leaves MAG alone (23 Nov 2026):** upstream HD Edition's dxwrapper.dll
  1.9.8700.25 (`[d3d9] AnisotropicFiltering = 1`) reads back MIN LINEAR as ANISOTROPIC but MAG LINEAR as LINEAR (its
  captures: 16:2, 17:3 on the game's own draws and HUD 2's); 0.7.1's 1.3.7700.25 turns both. The bench's wrapper table
  takes the rule by the DLL's version (classic.cpp WrapperOf). `[run: research\experience\bench\proof\e2a9e0b39070cdb4]`
- **Light indices are not 0-7 (23 Nov 2026):** rp8 enables each light by its light record's
  own index (rp8.dll FUN_06d2d032: `LightEnable(record+8, ...)` after `SetLight`), and Direct3D takes any index (8
  active at once). The ship dealer's 3D ship, HD Edition 0.7.1 at 1280x800: the first visit lit by lights 1, 5 and 16
  (the white key light at 5), the second by 3, 5 and 9 (the white key light at 9). A capture that reads indices 0-7
  loses lights (it lost the key light of the second visit: the replay drew the ship dark). `[run:
  research\experience\bench\proof\7cbeb4e883687c1d\runs\1280x800_hud2docked\capture frame_3 / frame_6]`
- **Materials of the interface:** DcDt-family (Shading 0x6ED268C / 0x6ED26AC / 0x6ED26DC / 0x6ED2714), `ui_*` =
  HUDIconMaterial and `anim_hud*` = HUDAnimMaterial (FLMaterials, `EXE\dacom.ini` [MaterialMap]): stage 0 MODULATE
  (texture, diffuse) for colour and alpha, stage 1 off, LIGHTING 1, SPECULAR 0, blend off or SRCALPHA / INVSRCALPHA,
  address mode from the texture block (+1). Text (0x403EA0): LIGHTING 0, COLORVERTEX 1, CLAMP, ZFUNC ALWAYS, ZWRITE 0,
  CULL NONE, CLIPPING 0; per glyph run (0x4042C0) blend off / ONE+ONE / SRCALPHA+INVSRCALPHA. Cursor (0x41F150): Z off,
  alpha test off, blend by cursor type (table 0x41F700). `[code]`
- **Text, seen on the device (22 Nov 2026):** the capture of the text draws confirms the text rows above at
  every size: MIN / MAG POINT, MSAA off on the device (dxwrapper), CLAMP, LIGHTING 0, COLORVERTEX 1, CLIPPING 0, ZWRITE 0,
  SRCALPHA / INVSRCALPHA, MIP the frame's stage-0 value. How the text's pages and quads are made: `docs\game\README.md`
  "The interface's text". `[captured]`
- **Rich text's tiles, seen on the device (22 Nov 2026):** one screen quad per BigImage tile (0x404720) with the
  text pass's states but MULTISAMPLEANTIALIAS 0, MIN / MAG POINT, CLAMP, SRCALPHA / INVSRCALPHA, the tile A1R5G5B5; every box
  up to 4K was one tile (4096 x 2048 the largest). How the surface is made: `docs\game\README.md` "The rich text". `[captured]`
- **The forced 8x MSAA is not repeatable (22 Nov 2026, bench unit C2b, the test PC's NVIDIA card):** the same commands drawn
  through a copy of HDE's chain four times gave pictures differing in 77-656 px by 1-2 (edges of the job board's panel
  lines), and in one earlier run 4 px by up to 21 at a line's end; with the copy's `AntiAliasing = 0` the four pictures were
  bit-identical. A pixel check between two of the bench's own pictures must not ride on it (`text_check.ps1`'s builder pair
  goes through a copy with it off). `[measured]` (run pruned since)
- The Win3D helpers 0x4223D0 / 0x422410 set stage 0's ADDRESSU / V to CLAMP / WRAP (Freelancer-Decomp calls them
  "filter linear / point": wrong, D3D8 types 0xD / 0xE are the address modes). `[code]`
- **HUD 2's draws on the device (22 Nov 2026, bench unit C6, HD Edition 0.7.1, flight and docked):** FLvibed's kit
  (`core\ui\hud2_kit_d3d8.cpp` Submit) reaches the device as set, MIN / MAG LINEAR read back ANISOTROPIC and MAXANISOTROPY 16
  (dxwrapper); what the kit leaves to the game is Direct3D 8's default at every draw (SHADEMODE gouraud, DITHER 0, WRAP0 0,
  MSAA 1, stage 0's LOD bias, max mip level, ADDRESSW, argument and result registers) but CLIPPING, which is what the game's last
  draw left: 0 after the UI's models, 1 after a 3D view. `[captured]`
- **The card's first use of a texture (same date, the same NVIDIA card through dxwrapper 1.3.7700.25, 8x MSAA + SSAA):** the same calls on a
  fresh device shade a few glyph columns of HUD 2's text otherwise than the game (39 px over 2 at 1280x800, up to 17); drawn a
  second time on the same device they equal the game's frame (0 over 2). The game's own frames of identical calls show both
  values at some of those columns. The bench draws after a warm-up and counts the columns where warm and cold differ as the
  card's spread (`tools\bench\classic\hud2_native.cpp` WarmUp). Not tried on the classic art (C1b's 1920x1080 column may be
  the same). `[measured]`
- **The same calls, two processes, other edge pixels (22 Nov 2026, bench unit C6, same card and chain):** at the live
  1920x1080 frames' top-left badge, a software reference of the frame's own logged draws (exact float positions, Direct3D's
  standard 8x sample pattern, one shade per pixel at its centre, a plain average) gives the game's pixels exactly (67,89,111:
  2 of 8 samples on the bright ring), while the bench, sending the same calls through a copy of the same chain, gets values that
  are no count of eighths (79,118,144) at 20 thin-triangle edge pixels, in every picture. Docked 1280x800's prompt bar (its
  glyphs drawn at 1.2 texels a pixel, the only text that small): 35 px, interior ones too, where every bench picture gives one
  value and the game's frames of two runs another (76 against 89). Neither moves with: anisotropy off, alpha test on, a LOD
  bias, a Present between warm-up and picture, a longer or shorter history, the x87 precision (24 / 53 / 64), ReShade out, the
  plain Direct3D 9 path. Not explained. `[measured]` (run pruned since)
- **Not the driver's per-program profile (22 Nov 2026, bench unit C6, driver 621.35):** read through NVAPI's settings
  database, read only (`tools\bench\classic\nvdrs_read.py`): `freelancer.exe` matches NVIDIA's predefined profile
  "Freelancer", which holds three settings, all predefined: SLI mode 3, SLI GPU count 2 and 0x1095DEF8 = 0x02C00011 (no name
  from the driver; 1 292 of the 1 293 profiles holding it hold an SLI mode too). `flbench.exe` has no profile: the global
  one applies, which is the base profile (shader cache size, VRR requested, G-SYNC on: the machine's own settings), and it applies to
  `freelancer.exe` as well. Nothing in it touches anti-aliasing, filtering, LOD or gamma, and the test PC has one NVIDIA card
  (no SLI). The bench run under the name Freelancer.exe was not made (the no-games guard refuses any start of a file of that
  name). `[measured]`
- **HUD 2's draws are supersampled in the game too (same date):** HUD 2's draws turn alpha test off, yet the game's frames
  match the bench's picture with the transparency supersampling on (live 1920x1080 frame 1, HUD 2's pixels: 85 over 2) and
  not without it (18 281: the plain Direct3D 9 path with `FLBENCH_NO_SSAA=1`, multisampling alone). At the docked prompt bar's
  remaining pixels the game's value is neither (e.g. (1041,768): game 72, bench with it 84, without it 76): the class stays
  "the card's other answer", cause unknown. `ADAPTIVETESS_Y = 0` set on the draws gives the untouched picture (18 px apart):
  multisampling alone, not "multisampling off" as C6b read it (glyph interiors shade the same either way; the edges differ
  from the no-AA picture at 27 914 px). `[measured]` (run pruned since)
- **The card's two resolves: what "the card's spread", "its other answer" and "its states" are (23 Nov 2026, bench unit C6,
  same card, driver and chain; all measured in the bench and on the captured frames, no game run):** under the supersampling
  the card downsamples each **8x4-pixel block** of the 8x back buffer in one of two ways: the gamma-correct mean of a pixel's
  samples (sRGB decode, mean, encode: white over black for 8..0 samples reads 255, 241, 225, 207, 188, 165, 137, 99, 0) or
  their plain mean. The samples are the same; the plain block is the darker one wherever a pixel's samples differ.
  - *Proof at two-colour pixels:* the live 1920x1080 frames' badge (flat triangles, C6b's "no count of eighths"): game
    (57,71,90) and bench (68,100,122) are the plain and the gamma-correct mean of the same k = 2 of 8 mix of the fill
    (37,36,48) and the ring (116,179,218); the same fit holds within 2 at all 9 two-colour pixels there. Over black the game's
    block is the gamma-correct one too (60,95,117 = the bench's).
  - *One direction per block:* of 2 383 block events (a bench picture differing from another picture or from the game inside an
    8x8 tile) 2 374 have every differing pixel on one side, darker or lighter in every channel; many sit in one 8x4 half.
  - *Which block gets which is not fixed by the calls:* the same frame drawn again on one device (`FLBENCH_REPEAT`) differs at
    11-180 px over 2 from frame to frame; the game's own four frames of one docked page differ at 16-41 px (57 over the four).
    Reading the same back buffer twice gives the same picture (`FLBENCH_REREAD`: 0 px). With `ADAPTIVETESS_Y` 0 on every draw
    through the chain (multisampling alone) the picture is single-valued (0 px over 15 repeats) and far from the game
    (45 232 px).
  - *What moves the share of each:* how the triangles arrive. One triangle a `DrawPrimitiveUP` call (`FLBENCH_CHUNK=1`) makes
    300-600 px differ from frame to frame and brings out the blocks no plain repeat showed: the docked prompt bar's 35 "stable"
    pixels (C6b, C6c) then equal the game's value, all 35 in one frame. A sleep after every draw moves it too (misses against
    the game 170 -> 95-110). Not found to matter: the vertex pointer's alignment, the texel footprint's shape (u or v scaled
    3-15 %), a state-call padding of the command stream, one CPU core, a read-back between the draws, a 3D scene stand-in
    (20 000 depth-tested triangles, or a supersampled textured fill) before the Clear, the Clear's flags and alpha byte, a
    no-op rewrite of every sample before the resolve, anisotropy 2 to 16.
  - *So* a bench picture and a game frame of identical samples differ where their blocks were resolved differently, and the
    game's frame fails a strict pixel rule against its own next frame. `tools\bench\classic\resolve_states.py` judges a
    frame against a set of bench pictures block-wise (equal to some picture, or between the two means with the whole block on
    one side); a bench drawn 1/16 px off leaves 1 233 px by it. What decides a block's way inside the card is not known (the
    behaviour fits a per-block compression state of the multisampled surface that depends on when blocks are written back).
  - Run-to-run spread, settled: `drawer8.cpp` (5 Dec 2026).
  - *Judged where the element rule judges*: the proofs' second reference holds to the pixels the
    element check judged (`resolve_states.py --mask`); over the whole frame it had failed HD frames for misses in the overlays'
    panels (the capture's own calls replayed, judged by no rule). Classic frames get it too, only where the install's
    dxwrapper multisamples (`frame_check.ps1`). What the two HD Editions' wrappers do that the bench models: both
    dxwrapper.ini `[d3d9] AnisotropicFiltering = 1, AntiAliasing = 1` (upstream also `DepthBiasFactor = 60`), D3d8to9 on; the
    bench draws through a copy of the install's own chain, so the 8x MSAA, the SSAA at BeginScene and the card's resolves are
    the wrapper's own there; what the bench reads back is the wrapper table's (`WrapperOf`: 1.3.7700.25 reads MIN and MAG
    LINEAR back as ANISOTROPIC, 1.9.8700.25 MIN only).
  `[measured]` (run pruned since)
- **The game against itself, and the bench against itself** (23 Nov 2026): two engine walks of HD
  Edition 0.7.1 at 1280x800 (flight, the same eight moments) give game frames at most 1 apart in any channel; the bench's
  composite of one frame drawn by five processes differs between them at up to 48 px over 2 (max 5), its replay at about 264 px
  over 0. So a frame's leftover misses that move between the bench's own draws are the card's, judged against several draws
  (frame_compare.py's second runs); the ones every draw repeats are the drawer's. `[measured]`
- **The game's floats run at the x87's 24-bit precision** (23 Nov 2026): the game creates its device
  without D3DCREATE_FPU_PRESERVE (dacom.ini [RenderPipeline] behaviour 0x40), so Direct3D leaves the x87 at 24 bits, and the
  32-bit build still adds some floats on the x87 (a float a call returns, in ST(0), added before it is stored): HUD 2's
  `cx += Text(...) + gap` (hud2_parts.cpp DrawContext) rounded each step to a float in the game and once at the end in the
  bench (the CRT's 53-bit default): 1 ulp apart at 4K (624 vertices of a context prompt's glyph, HD Editions). The bench's
  replays hold 24 bits while a frame runs (`tools\bench\replay.h` GamePrecision): 1 080 flight and fight records of the
  three installs replay bit for bit. `[measured]` (`research\experience\bench\proof\7cbeb4e883687c1d\runs\3840x2160_hud2flight`)
- **The texture matrices are device state the game leaves standing**: a still material's draw holds D3DTS_TEXTURE0 as the last
  animated material's bind set it (the HUD's scanline / edgepulse UV transforms), and D3DTS_TEXTURE1 as it stood when the UI
  pass began (a 3x scale in the captures: no UI draw sets it); with TEXTURETRANSFORMFLAGS off on both stages the card still
  shades such a draw differently when the matrices differ (0.7.1 StatusBackground at 1280x800: a 1 px column +3 at x 998 in
  every bench draw, gone with the game's standing matrices). The drawer sets a stage's matrix only where the material's bind
  does (cmd.h Stage::ttSet) and starts the pass from the capture's entry matrices. `[measured]`
  (`research\experience\bench\proof\7cbeb4e883687c1d\rejudge2\`)

- **The Direct3D 9 device under the chain, read in the game (23 Nov 2026):** the capture's probe
  (`FLVIBED_CLASSICREF_PROBE`, `tools\test\mptest\flmptest_classicref.h`; the bench's twin `FLBENCH_PROBE`, `drawer8.cpp`; both
  `tools\bench\classic\d9probe.h`, compared by `probe_compare.py`) finds it without a reference on the d3d8 device:
  d3d8to9's device (dxwrapper.dll) -> +0xC dxwrapper's d3d9 device -> +0x8 the device of the folder's d3d9.dll (ReShade),
  read there. Game and bench devices are made alike: behaviour 0x40, back buffer X8R8G8B8 8x MSAA quality 0, depth D24X8
  8x, DISCARD (dxwrapper turns rp8's COPY to it for the multisampling), windowed; only the presentation interval differs
  (game ONE, bench IMMEDIATE). At HUD 2's draws every Direct3D 9 state the draws use is equal (ADAPTIVETESS_Y 'SSAA',
  SRGBWRITEENABLE 0, SRGBTEXTURE 0, scissor off in both); apart are only fog end / density, stencil ref, point size min /
  max, POSITIONDEGREE and sampler 1's MAXANISOTROPY (stage 1 off). `[run: research\experience\bench\proof\cae54b0bc201c235\runs_probe_every_draw\1024x768_hud2docked]`
- **MULTISAMPLEANTIALIAS as logged is the device's (same date):** at all 12 084 draws of both HD Editions' docked0 walks
  (1024x768, 180 frames each) the Direct3D 9 device held the logged value (0 at the text pages, 1 elsewhere). Upstream's
  dxwrapper 1.9.8700.25 reads stage 0's MIN back ANISOTROPIC at the text pages too (the game sets MAG then MIN POINT there,
  0x417F10); 0.7.1's 1.3.7700.25 reads POINT. A replay that sends the logged states (render states, then MAG, then MIN
  ANISOTROPIC) leaves multisampling ON through 1.9 where the game's device had it off: upstream docked0 frame 146's only
  miss ((711,677), a text page's texel edge at v 9.000: game 135, replay 100). The drawer sends a logged OFF again after the
  stage states, as rp8 sends render states at the draw (`drawer8.cpp`). `[run: research\experience\bench\proof\bc51e9c6d0be12fe\runs\1024x768_docked0]`
- **The HD darkening is the card's resolve, decided by the surface's history (same date):** the 3-8 levels darker pixels of
  HUD 2's small text on both HD Editions (0.7.1 1024x768 "CLOSE" prompt (931..935, 708..715): game 164 at (931,708), bench
  and every replay 171) are in the frame at its write and unchanged up to the Present (ReShade's effects come after the
  Present: 1-5 levels at those pixels after it, outside the capture); so no post-process. With the back buffer read back
  after every logged draw the pixels change only at logged draws, equal the bench's after each one, and the frame equals
  the bench there (frames 2 and 6, all 23 pixels): no unlogged call. With no read-back before the frame's write the same
  pixels come back darker, value for value. A resolve between the draws (CopyRects: d3d8to9's resolve of the multisampled
  surface) changes how the card resolves those blocks later, which is the card's per-block resolve (above, "The card's two
  resolves"), decided by the surface's state when the draw arrives: one read-back right after the capture's clear leaves
  the darkening; one right before the prompt's draw (after the panel under it) removes it. It is not the calls plus the
  resolves either: with the back buffer resolved after every logged draw in the game (`FLVIBED_CLASSICREF_SYNC`) the HUD 2
  walks proved worse against the unsynced bench (0.7.1 104 / 130 frames, upstream 98 / 130; unsynced 118 and 111), and
  with the bench resolving after every draw too (the same variable in the judges' environment, `drawer8.cpp`) three of
  them came out 4 / 8, 7 / 10, 9 / 10 (unsynced 6 / 8, 10 / 10, 9 / 10). So no call sequence the bench can send fixes which
  way a block resolves; the judge's two-resolves rule stays the only handle. `[run: research\experience\bench\proof\cae54b0bc201c235\runs_probe_*\1024x768_hud2docked, ...\runs\*_sync]`
- **A resolve once per frame before HUD 2's pass does not remove it (27 Nov 2026):** the DLL's StretchRect of the 8x
  multisampled back buffer into a DEFAULT-pool render target at the start of `coreframe::OnRenderOverlay` (lane
  hddarken, f82c4044; logged "the back buffer's resolve before HUD 2 on (format 22, multisample 8, 1024x768)") left
  0.7.1 1024x768 hud2docked frame 2 value for value as before ((931,708) game 164,175,187, bench 171,182,195; 6 / 8
  frames proven before and after). It sits where the probe's "after the clear" read-back sat, before HUD 2's panel
  (draw 3) and text (draw 4); only one between those draws matched the probe. A per-frame copy into system memory (the
  probe's kind) cannot ship: one CopyRects from the back buffer breaks every later Reset under d3d8to9
  (`engine.md` "Device Reset"). `[run: FLvibed-lane-hddarken\scratch\evidence_071_after]`
- **The bench's history does not move the last 0.7.1 stray (27 Nov 2026):** 0.7.1 1024x768 hud2docked frame 5, pixel
  (237,318): game 20,29,45, the lane's bench 18,25,42 in every draw (about 140, fresh and in-process). Unchanged by: a
  Clear of TARGET only, no `warm.fill`, the resolve target made before the first draw, a resolve after every draw,
  `FLBENCH_MSAA_AS_SENT`, and no resolves at all. Not tried: the game's presentation interval (it would be set inside
  dxwrapper) and the game's earlier frames with their Presents. The bench's whole frames land in two groups, about 31-45
  or 260-280 px off the game, whatever the switch. Upstream frame 5 (307,234) matches in 21 of 21 draws.
  `[run: FLvibed-lane-hddarken\scratch\stab\RESULTS.md, sections B and D]`
- **The game moves there, not the bench (27 Nov 2026):** two later proof runs with the same lane DLL (resolves before
  HUD 2's text, lane hddarken 2ceb7734) both drew (237,318) as 18,25,42, the bench's value, and both were proven 8 of 8.
  Between those two game runs, same build and same draw list, 57-226 px per frame differ, max 12-15 (frame 5: 134 px, 64
  over 2, max 13); `frame_compare.py`'s 23 Nov measure (0.7.1 1280x800 frame 0, no resolves) had two game runs at most 1
  apart. The spread exists without the fix too: the same pair with main's DLL differs 4-804 px per frame, max up to 21
  (frame 5's block 18,25,42 in both; verdicts 6 of 8, the darkening misses); whether the fix moves it is not known (frames
  0 and 5: 4 px over 2 without, 75 and 64 with; one pair each). Every one of the 1,403 pixels over 2 (both pairs) lies
  under HUD 2's own DrawPrimitiveUP text draws (fvf 0x144, textures 1024x128 / 1024x64), byte-identical between runs, many
  fully covered by one quad; the text page sizes that differ belong to game text drawn off screen (ruled out). Likely the
  card's resolve (dxwrapper's 8x MSAA with transparency supersampling), not shown directly: no 8x4 grid singled out. The
  bench's own redraws of one list hold either game value at most of them, but never run1's at main-pair frame 5
  (188,60..63), and the two lists share no value at 28 lane-pair pixels.
  `[run: FLvibed-lane-hddarken\scratch\pair\, FLvibed-lane-benchcrash\scratch\pair\, FLvibed-lane-hddarken\scratch\cause\RESULTS.md]`
- **Transparency supersampling off for HUD 2 makes the game repeat itself (27 Nov 2026):** dxwrapper sets
  `D3DRS_ADAPTIVETESS_Y` (181) = 'SSAA' at each BeginScene (NVIDIA's transparency supersampling). The kit's Submit reading
  181 and setting 0 for HUD 2's layers only when it reads 'SSAA' (value put back after), with each glyph quad padded by one
  empty texel (lane hddarken f04e98b9): two game runs of 0.7.1 1024x768 hud2docked equal in every frame (frame 3: 24 px at
  1 level, none on HUD 2; frame 4 random mission content); the bench's HUD 2 100.00 % exact, max 0, the card's spread 0 px
  in all frames; both runs 8 of 8. The 8x multisampling stays on; the text is lighter and crisper
  (`build\package\ssaa_look.png`, not in the repository). Bench side: 181 logged by the capture, sent only on a
  supersampled device. Open: bench_level1 (stored records recorded before the change; blended area up 6-9 % by the
  padding), vanilla's answer for 181, the flight HUD, upstream HD Edition. Other sizes, the HDE menus walks at main
  553c944d: hud2frontend 20/20 at 1024x768, 2560x1080, 3840x2160; hud2windows 26/26 at 1024x768, 1920x1080, 2560x1080
  (the 1-16 px misses of the walks before the change gone), 25/26 at 3840x2160 (f3_navmap+2, 2 px past the card's two
  resolves). Re-run 28 Nov 2026 on main (hud2windows 3840x2160, `flbench prove --sizes 3840x2160 --walks hud2windows`,
  after the resolves before HUD 2's text were removed): UP 26/26 (`proof\bc51e9c6d0be12fe\verdict_hud2windows.txt`) and
  HDE 0.7.1 26/26 (`proof\cae54b0bc201c235\verdict_hud2windows.txt`): the f3_navmap miss did not repeat.
  Menu cells, 28 Nov 2026, flbench built from main 55cd5e14, `--walks hud2frontend,hud2windows`: all 5 sizes, both walks, 20/20
  and 26/26 PROVEN on HDE 0.7.1 at 1024x768, 1280x800, 2560x1080 (`proof\cae54b0bc201c235\verdict_hud2frontend+hud2windows.txt`),
  on UP at 1280x800, 1920x1080 (`proof\bc51e9c6d0be12fe\verdict_hud2frontend+hud2windows.txt`) and on VAN at all 5 sizes
  (`proof\647a25d28fb1feae\verdict_hud2frontend+hud2windows.txt`); the 23 Nov verdicts they replace are kept as `before_unit3_*`.
  `[run: FLvibed-lane-hddarken\scratch\ssaa\RESULTS.md; research\experience\bench\proof\bc51e9c6d0be12fe\]`
- **With it, the resolves before HUD 2's text are not needed (27 Nov 2026):** two prove pairs without them (lane
  hddarken ab4989ec): 8 of 8 each, the bench's HUD 2 100.00 % exact, spread 0, the CLOSE darkening gone; game against game
  at most 1 level (first pair 3-52 px on HUD 2 in three frames, second pair 9 px in one; not repeating). The lane drops
  them, and with them the Reset hazard of the copy. `[run: FLvibed-lane-hddarken\scratch\nores\, scratch\nores2\]`

### Material animation time
Shading.dll reads no clock (no time function in its file): FImaInstance::Tick 0x6EC72A0 adds a dt it is given. The exe
gives it: 0x41B2E0(dt) -> TextureLib vt+0x20(0, dt), MatAnimLibrary vt+0x18(-1, dt); called from WorldUpdate
0x54B000, 0x558C10 (not while GamePaused), 0x573EB0 and the load frame 0x578F70. Owning the frame dt owns the
animations. `[code]`

### HD Edition's interface plugins (0.7.1)
- **FLSharp 0.8.0** (= its tag v0.8): menu button slides (13 UpdatePosition calls 0x56FB13..), dealer rep text
  (0x480739, 0x4B9462), waypoint and name fixes in the nav map / target list / current info, resolution list
  (0x5B17AE), copy-paste (0x57CE3C). **No dealer-window, maneuver-frame or cursor-colour patches in 0.7.1:** those
  came in FLSharp v0.9 / v0.9.2; upstream HDE ships 0.9.2 (0x4417E7, 0x441862, 0x441D28 in its binary).
- **HudStatus 1.0.0.0:** one write, exe 0x5D85F4 (the status owner's vt[0x38], vanilla stub 0x401E90) -> its
  player-ship view ("The 3D views belong to the panels' owners" in `docs\game\README.md`).
- **HudWeaponGroups 1.0.0.0:** exe 0x4DB6A5 (JNZ +0x13 -> +7) and 0x4DB6B7 (JMP -> PUSH 0): HUD_Status's first update
  with a live ship always selects and activates weapon group 0; reads `HudShift.ini` `[HUDShift]`; adds its group
  buttons through HudFacility.dll (`_IHudFacility`; HudFacility itself not read yet).

### State blocks
*Measured 23 Dec 2026 on HD Edition 0.8, from outside the process (its private bytes and free address space).*
- **dgVoodoo 2.54** (HD Edition's for AMD and other cards) never gives a deleted state block back: 2000 made and deleted in flight took 166 MB,
  about 85 KB each; no load, Reset or change of size returns it. The game makes none (HD Edition alone: flat). DxWrapper and dgVoodoo 2.86.2 give them back.
- So no pass of FLvibed's makes one: `core\game\render_state.*` reads the states a pass moves and sets them back (`module_lint.py` holds it).

## How the interface is drawn: the pieces the bench's design checked

Read in HD Edition 0.7.1's exe through the disassembler for the bench's design (22 Nov 2026; `docs\design\bench.md`).

| Piece | What decides it | Evidence |
|---|---|---|
| The interface pass | `UiRender` 0x59E300: five render states (through the pipeline, vt+0xF0), the UI camera 0x67DBF8, the control list 0x67DBE8, roots with state bit 1 by layer +0x70 then depth +0x68 (vt+0x34), then icons 0x559C20, lines 0x5A2A20, text 0x417F10, the cursor | decompiled; decomp `win3d.cpp:1148-1203`; `docs\game\README.md:1315` |
| Camera | 0x59D5A0: half-angle 27.216 deg, near 0.1, far 1000; HD Edition's fit: jflp rewrites 0x59D5FD per aspect ratio | `docs\game\README.md:1306` |
| Models, materials | 514 files in `DATA\INTERFACE`; meshes in `interface.generic.vms` (three vertex formats); 984 materials of three types plus two name rules (`EXE\dacom.ini:166, 180`): five material kinds, all fixed-function state tables; 829 TGA, 83 DXT; 52 files with `MaterialAnim` | survey script, first round; decomp `docs\re\shading.md:14-22` |
| Text | `CreateFontIndirectA` (antialiased, 0x415A80), measured with `GetTextExtentPointW` / `GetCharWidthW`, drawn by `ExtTextOutW` into a 5-5-5-1 texture, alpha = "not black" (0x4127D0, 0x412CC0); alpha test GREATER 0 (`dacom.ini` `[RenderPipeline]`) cuts its edge | read in HD Edition; decomp `font_imp.cpp:320-490`, `font_atlas.cpp:94-96, 438-480` |
| Positions | float immediates in the exe; `HudShift.ini` lists 229 | `docs\game\README.md:1250-1258` |
| The exe as an image | base 0x400000, size 0x2CF000, **relocations stripped**, no TLS; imports Common, DALib, DACOM, Movie, ImeUI and the shared C runtime | PE header read this round |
| Start-up | mutex, EULA, config, window (0x4246E0), `InitializeEngine` 0x5B1300 (DACOM libraries from `dacom.ini`, pipeline, data), then the loop | decomp `docs\re\winmain.md:5-14` |
| FLvibed's reach | 410 game symbols, 254 of them code, found by byte signature; jumps written into the exe's code | `core\flexe.h` (counted), `core\hook.cpp:261-266` |
| Docked timing | board, news, ship dealer open through the NavBar's slide 0x4424F0 -> 0x441EA0 | an audit note (development history); 0x44BA60 and FLSharp's patches as the classic renderer critique cites them, not re-read |
| Plugins | `dacom.ini` loads FLSharp (:40), HudWeaponGroups (:43), HudStatus (:45) and more; the last two have no source here | the install |
| Not in the disassembler | rp8.dll, Shading.dll, the plugin DLLs | `research\ghidra\bin_hde071\` listed |
| Librelancer | draws the same files with its own layout, text and shaders: a format reference, not 1:1. MIT | the clone at b05b089 (16 Nov, Codeberg) |
| The decomp | builds the whole client, vanilla 1.1 only; jflp and HudShift crash it; public domain by its `LICENSE`, yet derived from the game's binary | `docs\game\references.md:145-149` |
