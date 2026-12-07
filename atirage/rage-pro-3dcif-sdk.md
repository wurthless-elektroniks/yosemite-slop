# 3D RAGE / RAGE II / RAGE PRO: what ATI's 3D RAGE PRO SDK 4.1 says about the 3D engine

These notes come from ATI's *3D RAGE PRO Windows 95 Software Development Kit 4.1*
(1997). The SDK documents **ATI3DCIF**, ATI's own C rasterisation API for the
mach64-derived Rage chips. It is an API manual, so it has **no register
addresses or bit layouts**. What it does give is the feature set of each
generation, the exact state model the driver exposes, the value ranges, a lot of
behaviour the hardware must have, and two memory formats in full: the texture
tiling swizzle and VQ textures.

They are meant as background for 3D in MAME's `atirage` device (mach64 GT /
Rage I, Rage II/IIC, Rage Pro) and for describing the Rage pixel pipeline in
PPDL. Anything about the register level is still open until the low-level
drivers are examined (see the last section).

## Source tags

| Tag | Meaning |
|-----|---------|
| **[S]** | *3D RAGE Windows 95 Programmer's Guide*, P/N SDK-C02700 rev 1.30 (FrameMaker, July 1997, 116 pp), and `ATI3DCIF.H` rev 2.41. Official ATI, API level. |
| **[X]** | ATI's sample code and data in the SDK (Knight demo by Aaron Orenstein, R3TEXCMP, RPROEX1-4, SPECULAR, ATIVQCON), and ATI's white papers `vq_v3.doc` and `agp.doc`. Official, but sample code is not a specification. |
| **[V]** | Checked in this session by running code on the SDK's own data (decoding the VQ files, testing the tiling swizzle). |
| **[I]** | Inference from [S]/[X]. Plausible, unverified. Treat as a hypothesis until a driver or a real card confirms it. |
| **[MAME]** | MAME mainline, `src/devices/video/atirage.cpp`, checked at commit 812dce4c9ad2 (2026-12-04). |

## Contents of the SDK

| Item | Use for emulation |
|------|-------------------|
| `docs/ragesdk.pdf` | The programmer's guide [S]. Chapters 3 and 4 list what Rage II and Rage Pro added. |
| `include/ATI3DCIF.H` | Newer than the PDF: has `C3D_ERS_ENHANCED_COLOR_RANGE_EN` (36), `ATI3DCIF_RenderPrimMesh`, and the second texture coordinate set in `C3D_TLVERTEX`, none of which the PDF documents. |
| `lib/ATI3DCIF.LIB` | Only a stub that loads `ATI3DCIF.DLL` at run time (built from `Q:\DRV\ATI3DCIF\SRC\aticif2.cpp`). **The DLL that turns states into registers is not in the SDK.** |
| `help/SDKAPI.HLP` | WinHelp version of the PDF. |
| `docs/vq_v3.doc` | ATI white paper on why the Rage Pro uses VQ. |
| `docs/agp.doc` | ATI white paper on AGP "execute" mode. |
| `samples/Knight/common/Ati3dTile.cpp` | **The texture tiling address swizzle.** |
| `samples/Knight/common/vqt.cpp`, `samples/Rproex4/vqlib.cpp` | VQ file loaders: the VQ memory layout. |
| `samples/Knight/data/*.vqt`, `bmpetc/*.vqt` | Real VQ textures (codebooks + index maps). Good test data. |
| `bin/*.exe` | Rage Pro-only test programs. R3TEXCMP and the Knight demo drive almost every state. They would make good test cases on a PC driver with a Rage Pro. |

ATI's sources call the Rage Pro **"Rage3"** (`// Rage3:` comments in the
header, `#ifdef RAGE3` in R3TEXCMP), and the header's description says "GT 3D
hardware acceleration", after the 264GT (mach64 GT) **[S][X]**.

## Generations

| Feature | 3D RAGE (264GT) | 3D RAGE II (GT-B) | 3D RAGE PRO |
|---|---|---|---|
| Gouraud, flat, solid shading; perspective-correct texturing; texture lighting; alpha blending; fog; dither (8/16 bpp); YUV (video) textures | yes | yes | yes |
| Filter modes | 5 (`C3D_ETFILT` 0–4) | 5 | 7 (adds 5 trilinear, 6 bilinear-min/point-mag) |
| Z buffer (16-bit only) | **no** | yes | yes |
| CI4 / CI8 palettised textures | **no** | yes | yes |
| Second texture (compositing), clamp, LOD bias, specular, destination alpha test, VQ, texture tiling | no | no | yes |
| Triangle setup engine | no | no | yes ("1 million triangles") |
| On-chip texture cache | ? | ? | 4 KB |

Sources: **[S]** (intro, chapters 3 and 4, `C3D_ETFILT` notes). "Rage II doubles
3D performance and improves 2D by 20% over the 3D RAGE" **[S]**.

The guide's Rage Pro feature list also gives **[S]**: 128-entry command FIFO; 64-bit
memory interface up to 100 MHz (DRAM, EDO, SDRAM, SGRAM, WRAM), 1–8 MB; AGP 1x/2x
with sideband; edge anti-aliasing; sub-pixel and sub-texel accuracy; 3D output
modes RGBA32, RGBA16, RGB16, RGB8, ARGB4444, YUV444, YUV422; texture formats
including YUV422, CI4, CI8 and VQ; a filtered RGB scaler "for stretching the 3D
display"; dithering in 8 and 16 bpp.

> MAME's `atirage.cpp` notes that the 3D RAGE parameter FIFO has 48 entries but
> never reports more than 32 free **[MAME]**. The SDK's 128-entry figure is for
> the Rage Pro **[S]**. These don't conflict, but the FIFO depth is per chip.

## The pipeline as the SDK describes it

The guide describes three stages **[S]**:

1. **Texture mapper**: fetch texels from the frame buffer, filter them, then
   compare with the chroma key. A matching texel is **discarded** and the
   destination is left alone.
2. **Shader**: makes the shading colour (solid, flat or Gouraud) and, when
   texturing, combines it with the texel (texture lighting).
3. **Alpha blender**: blends with the destination pixel.

The Rage Pro adds stages, in this order as far as the API shows **[S][I]**:

```
texel fetch (primary) ─┐
                       ├─ composite (blend k/16 | modulate | add-specular) ─ chroma key / alpha mask
texel fetch (secondary)┘
   → texture lighting (none | modulate | alpha decal) with the shade colour
   → + specular (Rage Pro)
   → fog with the fog colour, factor = interpolated vertex alpha
     (or) alpha blend with the destination (the two share the alpha iterator)
   → destination alpha test, Z test, dither, write
```

Where the chroma key compares (before or after compositing), and the order of
Z test against alpha test, the SDK doesn't say. The driver will.

### Fog and alpha share the alpha channel

"Once enabled, the fog blending factor for each vertex is determined from its
alpha value. This does not cause a conflict between fogging and alpha blending
because the two operations are mutually exclusive" **[S]**. So the interpolated
vertex alpha is the fog factor whenever fog is on. Fog is interpolated only in
smooth shading ("to interpolate the fog across the primitive, the shading mode
should be set to smooth") **[S]**. The guide recommends fog over alpha blending
because it is faster: it blends with a constant colour and doesn't read the
destination **[S]**.

### The alpha blender is skipped for ONE/ZERO

With source factor ONE and destination factor ZERO "the alpha blender is
disabled and removed from the graphics pipeline", and the guide warns against
leaving other factors set with trivial vertex alphas because the blender then
stays in the data path **[S]**. So hardware (or the driver) treats ONE/ZERO as
"don't read the destination". For emulation timing this means a destination
read is only charged when blending is on **[I]**.

## Render state reference

All states are set with `ATI3DCIF_ContextSetState(hRC, id, &value)` **[S]**.
Values below are the enum numbers. Where the numbering looks like a hardware
field, it's flagged **[I]**. That has to be confirmed against the driver.

| ID | State | Values | Default |
|----|-------|--------|---------|
| 0 | `FG_CLR` (fog colour) | RGBA8888 | 0,0,0,0 |
| 1 | `VERTEX_TYPE` | 3 VTCF, 4 TLVERTEX (0–2 obsolete) | VTCF |
| 2 | `PRIM_TYPE` | 0 line, 1 tri, 2 quad, 3 rect (screen-aligned), 4 point | tri |
| 3 | `SOLID_CLR` | RGBA8888 | 0,0,0,0 |
| 4 | `SHADE_MODE` | 0 none, 1 solid, 2 flat (**last** vertex), 3 smooth | smooth |
| 5 | `TMAP_EN` | bool | off |
| 6 | `TMAP_SELECT` | texture handle | — |
| 7 | `TMAP_LIGHT` | 0 none, 1 modulate, 2 alpha decal | none |
| 8 | `TMAP_PERSP_COR` | 0 (none) … 9 (full) | 3 |
| 9 | `TMAP_FILTER` | see below | 1 (point min, bilinear mag) |
| 10 | `TMAP_TEXOP` | 0 none, 1 chroma key, 2 texel alpha to blender, 3 alpha mask (alpha bit 0 = 0 → not drawn) | none |
| 11 | `ALPHA_SRC` | see below | 1 ONE |
| 12 | `ALPHA_DST` | see below | 0 ZERO |
| 13–15 | `SURF_DRAW_PTR/PITCH/PF` | address (8-byte aligned), pitch in pixels (multiple of 8), pixel format | desktop |
| 16 | `SURF_VPORT` | rectangle; moves the coordinate origin, and clips | desktop |
| 17 | `FOG_EN` | bool | off |
| 18 | `DITHER_EN` | bool | **on** |
| 19 | `Z_CMP_FNC` | 0 never, 1 <, 2 ≤, 3 =, 4 ≥, 5 >, 6 ≠, 7 always | always |
| 20 | `Z_MODE` | 0 off, 1 test only, 2 test and write | off |
| 21–22 | `SURF_Z_PTR/PITCH` | address (8-byte aligned), pitch in pixels | — |
| 23 | `SURF_SCISSOR` | rectangle, origin fixed at the surface's top left | desktop |
| 24–29 | composite enable, select, function, factor (0–15, default 8), secondary filter, factor-from-alpha | Rage Pro | |
| 30 | `LOD_BIAS_LEVEL` | 0–15 | 0 |
| 31–34 | destination alpha test enable, compare (same codes as Z), write select, reference | Rage Pro | always, ref 0 |
| 35 | `SPECULAR_EN` | bool | off |
| 36 | `ENHANCED_COLOR_RANGE_EN` | bool, undocumented | off |

Blend factors **[S]**:

| Code | Source factor | Destination factor | Alpha write select (Rage Pro) |
|------|---------------|--------------------|-------------------|
| 0 | 0 | 0 | write 0 |
| 1 | 1 | 1 | write 0xFF |
| 2 | Cd (dest colour) | Cs (source colour) | — |
| 3 | 1−Cd | 1−Cs | — |
| 4 | As | As | As |
| 5 | 1−As | 1−As | 1−As |
| 6 | Ad (Rage Pro) | Ad (Rage Pro) | Ad |
| 7 | 1−Ad (Rage Pro) | 1−Ad (Rage Pro) | 1−Ad |

The alpha write select reuses the factor codes and skips the two colour codes
(2, 3). That's a strong hint all three are the same hardware encoding **[I]**.
Rage I and II have only codes 0–5 **[S]**.

Texture filters **[S]**:

| Code | Minification | Magnification | |
|------|--------------|---------------|-|
| 0 | point | point | |
| 1 | point | bilinear | default |
| 2 | bilinear | bilinear | |
| 3 | "1×1 blend between maps" (nearest texel in each of two mips, blended) | point | mipmaps only |
| 4 | same as 3 | bilinear | mipmaps only |
| 5 | trilinear ("(2×2)×(2×2) between maps") | bilinear | Rage Pro |
| 6 | bilinear | point | Rage Pro |

"GT supports 2×2 MIN only if 2×2 MAG is turned on" **[S]**: on the 3D RAGE there's
no bilinear-min/point-mag mode, which is why code 6 is Rage Pro only. The
header's restriction list says mode 5 wasn't supported yet in that driver
build **[S]**. The secondary (composite) texture can only use filters 0, 1, 2
and 6, so the second texture unit has **no mipmap blending** **[S]**. Per R3TEXCMP's
readme, selecting a mip filter (3–5) for a texture that isn't a mipmap
**hangs the chip** **[X]**.

Texture lighting **[S]**:

- none: out = T
- modulate: out = T × C, where C is the solid, flat or Gouraud colour
- alpha decal: out = T × Ta + C × (1 − Ta)

The guide recommends modulate over alpha decal for speed **[S]**, hinting
that decal costs more in hardware **[I]**.

### Shading

Flat shading uses the **last** vertex of each primitive **[S]**. Solid shading
uses `SOLID_CLR`. Colours are always given as RGBA8888 regardless of the frame
buffer format; the driver converts **[S]**.

### Perspective correction levels

Ten levels, 0 (none, fastest) to 9 (full, slowest), default 3 ("recommended")
**[S]**. `C3D_CAPS1_ENH_PERSP` marks "enhanced perspective levels" as an added
capability **[S]**. The driver answers how a level maps to hardware: it's a W-ratio
threshold for **driver-side subdivision**, and no register changes. Within each piece
the RAGE II iterates a quadratic fit, and the Rage Pro gets per-vertex S, T, W and
presumably divides per pixel **[I]**. See
[rage-pro-3d-registers.md](rage-pro-3d-registers.md#perspective-correction).

### Dithering

On by default, and switchable only with `C3D_CAPS1_DITHER_EN` **[S]**. So the
earliest chips or drivers always dithered in 8 and 16 bpp **[I]**.

## Surfaces and coordinates

- Draw surface address must be a multiple of **8 bytes**, pitch a multiple of
  **8 pixels** **[S]**. That matches the mach64's DST_OFF_PITCH units
  (offset in qwords, pitch in 8-pixel units) **[I]**.
- Z buffers are 16-bit, 8-byte aligned, and "must have the same pitch in pixels
  and height in scan lines as the drawing surface", even though the API takes a
  separate Z pitch **[S]**. Whether the hardware has its own Z pitch is open.
- Frame buffer formats (`C3D_EPIXFMT`): 3 ARGB1555, 4 RGB565, 6 ARGB8888,
  7 RGB332, 8 Y8, 11 YUV422 **[S]**.
- The viewport (`SURF_VPORT`) moves the origin: vertex (0,0) lands at the
  viewport's top-left. In its `C3D_RECT`, `bottom` and `right` are the
  height and width **[S]**. Pixels outside it are still processed and
  only dropped "during the last stage of the rendering process", so huge
  off-screen triangles cost time **[S]**. So the hardware clips per pixel at write
  time, not in setup **[I]**. That matters for emulated draw time.
- The header's restriction list asks for coordinates pre-clipped to
  **X −2048…+2047, Y −4096…+4095** **[S]**. That's a hint at the width of the
  setup engine's integer coordinate fields (12-bit signed X, 13-bit signed Y)
  **[I]**.

## Vertices

`C3D_VTCF` (the only older type the Rage Pro still accepts) **[S]**:

```c
float x, y, z;      // screen space
float s, t, w;      // s = u/w, t = v/w, w = 1/w ("homogeneous")
float r, g, b, a;   // 0.0 to 255.0
```

`C3D_TLVERTEX` (Rage Pro, "faster than older vertex types") **[S]**:

```c
float sx, sy, sz, rhw;
uint32 color;       // B,G,R,A bytes in memory order (D3D-style)
uint32 specular;    // B,G,R,A
float tu, tv;       // NOT divided by w
float composite_rhw, composite_tu, composite_tv;  // second texture (header only; PDF says "reserved")
```

- TLVERTEX is the Direct3D TL vertex. The driver does the u×rhw multiply, so the
  hardware takes s, t and w per vertex, as on VTCF **[S][I]**.
- The second coordinate set: per the Knight readme the Rage Pro "can support
  separate 'U', 'V' and 'W' values for each texture map" **[X]**. So the
  second texture unit has its own perspective-correct iterators, not just a
  scaled copy of the first **[I]**.
- Z values should be scaled to the 16-bit range (0 to 2¹⁶−1) **[S]**. The samples
  pass colours as 0.0–255.0 floats **[X]**.
- Texture coordinates above about 10.0 "require additional processing by the
  ATI3DCIF driver" **[S]**. So the hardware's s/t range is limited and the driver
  rebases larger coordinates **[I]**.
- Primitives: lists, strips (`RenderPrimStrip`, adjacent primitives share
  vertices), and indexed meshes (`RenderPrimMesh`: vertex pointer array plus
  32-bit indices, used by the Knight demo's clipper) **[S][X]**. Quads,
  screen-aligned rects and points exist as types; points and rects were added
  after the first release (`C3D_CAPS1_POINT/RECT`) **[S]**.
- Triangles that cover no pixel centre aren't drawn, but still cost setup time
  **[S]**. So the hardware samples at pixel centres **[I]**.

## Textures

### General

- Textures **must be in video memory** (in local memory, or AGP memory on the Rage Pro)
  **[S][X]**.
- Width and height are powers of two, **up to 1024×1024**, and need not be
  square. Width and height are given separately as log2 values
  (`u32MaxMapXSizeLg2`, `u32MaxMapYSizeLg2`) **[S]**.
- A texture has **11** level pointers (`cu32MAX_TMAP_LEV`), base first, each
  level halving both sides (down to 1 in each). A 512×512 mipmap has 10 levels,
  256×128 has 9 **[S]**. The Knight demo fills every unused level pointer with the last
  real level **[X]**, and the VQ loader does the same from the 4×4 level down
  **[X]**. Drivers should program all 11 level addresses, so an emulator must
  not assume unused ones are valid **[I]**.
- Texel formats (`C3D_ETEXFMT`) **[S]**:

| Code | Format | Bits | Generation |
|------|--------|------|------------|
| 1 | CI4 | 4 | Rage II |
| 2 | CI8 | 8 | Rage II |
| 3 | ARGB1555 | 16 | all |
| 4 | RGB565 | 16 | all |
| 6 | ARGB8888 | 32 | all |
| 7 | RGB332 | 8 | all |
| 8 | Y8 | 8 | all |
| 11 | YUV422 (YUYV) | 16 | all |
| 15 | ARGB4444 | 16 | all |
| 20 | VQ | 2 per texel | Rage Pro |

Codes 3–15 are the same as the Rage 128's DP_GUI_MASTER_CNTL datatype codes
(3 ARGB1555, 4 RGB565, 6 ARGB8888, 7 RGB332, 8 Y8, 11 VYUY, 15 ARGB4444, from
ATI's Rage 128 register manual). So these numbers are very likely the
mach64-family hardware pixel-width codes that the Rage 128 inherited **[I]**.
VQ = 20 doesn't fit a 4-bit field and is probably a CIF-only code **[I]**.

### Palettes (Rage II and later)

- CI4 texels are byte-aligned nibbles, in the **high or low nibble**
  (`C3D_ECI_TMAP_4BIT_HI` = 1, `_LOW` = 2). Two CI4 textures can share one
  byte array **[S]**.
- A palette entry is R, G, B plus a flags byte. Flag 0x40
  (`C3D_LOAD_PALETTE_ENTRY`) loads the entry, 0x00 leaves the physical entry
  as it was. This makes "virtual palettes" of sizes other than 16 or 256 possible **[S]**.
- "The physical palette is changed each time a different texture is selected …
  the fast rate of physical palette updates may cause **visual artifacts on the
  screen**", so use one CI8 palette and at most 16 CI4 palettes **[S]**. So there is
  **one physical texture palette** reloaded on texture selection, and loading it
  can disturb the display. That points to the texture lookup sharing
  the DAC palette RAM **[I]**. The register-level drivers should settle this.
  It changes how an emulator has to store the palette.
- `ATI3DCIF_TexturePaletteAnimate` updates palette ranges cheaply **[S]**.

### Clamping (Rage Pro)

Per-texture `bClampS` / `bClampT`: coordinates above 1.0 are clamped so the
edge texel is repeated ("smear"). Without them the texture wraps **[S]**. The
clamp is a property of the registered texture, not of the context **[S]**.

### LOD bias (Rage Pro)

LOD bias 0–15 sets the "threshold stride" for switching to the next smaller map:
**stride = 1 + bias/16**, so from 1.0 to 1 15/16 texels per pixel **[S]**. The
bias only ever delays the switch to a smaller map. It can't sharpen below
stride 1 **[I]**.

### Compositing (Rage Pro)

- Needs texture mapping on and a primary texture selected; otherwise
  "behavior is undefined" **[S]**.
- The two maps may differ in size and format, with two restrictions:
  **YUV goes only with YUV**, and **an 8-bit format (CI4, CI8, RGB332, Y8)
  goes only with another 8-bit format** **[S]**. So the two units share a texel
  path whose width or colour space is fixed per draw **[I]**.
- Functions **[S]**:
  - 0 blend: `T = T1 × (1 − f/16) + T2 × f/16`, with f = 0–15 from
    `COMPOSITE_FACTOR` (default 8). Or f comes from the composite texture's
    alpha when `COMPOSITE_FACTOR_ALPHA` is set (default per texture with
    `bAlphaBlend`). f never reaches 16, so the result is never all T2 **[I]**.
    The morph demo maps its 0–256 level to `level/16` and switches to plain
    single-texturing at 0 and 256 **[X]**.
  - 1 modulate: `T = T1 × T2`.
  - 2 add-specular: `T = T1 × diffuse + T2`. R3TEXCMP marks it as
    "not implemented in this interface yet" **[X]**.

### Specular (Rage Pro)

Enabled with `SPECULAR_EN`. The per-vertex specular colour (TLVERTEX
`specular`) is added as a highlight **[S]**. It needs the TLVERTEX type, since
VTCF has no specular field **[S]**.

### Destination alpha test (Rage Pro)

Despite the name, this is closer to a classic alpha test with a selectable
input **[S]**:

- Choose an alpha source with the write select codes: 0, 0xFF, As, 1−As, Ad,
  1−Ad.
- Compare it with a single context reference value (`ALPHA_DST_REFERENCE`,
  default 0) using the Z compare codes.
- Pass: write the RGB, **and write the selected alpha into the destination
  alpha**. Fail: the destination is unchanged.
- If the source is a texel format without alpha, the alpha used is 0xFF.

### Chroma key and alpha mask

The chroma key colour is per texture (`clrTexChromaKey`, given as RGBA8888 and
converted). Texels **equal** to it aren't drawn **[S]**. Alpha mask drops texels
whose alpha **bit 0** is 0, which only works for formats with alpha (4444, 1555,
8888) **[S]**. For 4444 and 8888 that means the alpha's **least significant
bit** decides, not a threshold **[S][I]**.

## Texture tiling (Rage Pro), the full swizzle

`C3D_TMAP.eTexTiling` = `C3D_ETEXTILE_ON` tells the driver a texture is stored
"maximized for local reference" **[S]**. The CIF does not tile for you. The
Knight demo tiles textures itself with `Ati3dTexture::Tile()` in
`Ati3dTile.cpp` **[X]**. Its tables give the layout below. As a description
of the hardware format this is sample code, so treat it as **[X]**, but the demo
renders correctly with it on real cards.

Byte address bits inside a square region (S = x, T = y texel coordinate bits)
**[X][V]**:

| bpp | b0 | b1 | b2 | b3 | b4 | b5 | b6 | b7 | b8 | b9 | b10 | b11 | b12 | … |
|-----|----|----|----|----|----|----|----|----|----|----|-----|-----|-----|---|
| 8 | S0 | S1 | T0 | S2 | T1 | T2 | S3 | T3 | S4 | T4 | S5 | T5 | S6 | T6, S7, T7 … |
| 16 | 0 | S0 | S1 | T0 | T1 | S2 | T2 | S3 | T3 | S4 | T4 | S5 | T5 | S6, T6 … |
| 32 | 0 | 0 | S0 | T0 | S1 | T1 | S2 | T2 | S3 | T3 | S4 | T4 | S5 | T5, S6 … |

So:

- Each format has a **64-byte block** at the bottom: 8×8 texels at 8 bpp, 8×4 at
  16 bpp, 4×4 at 32 bpp. Inside it, the bits of each dword stay linear in S
  (never finer than a dword, as the code comment says).
- Above the block, S and T bits alternate (Morton/Z order) up to the smaller
  side's size. The comments call the irregular low bits a "deliberate stutter
  step".
- For **non-square** maps, the remaining bits of the longer coordinate
  are placed linearly above the square Morton region.
- **Bank XOR**: when the map is at least 8 KB (8 bpp: ≥128×64; 16 bpp: ≥64×64;
  32 bpp: ≥64×32), the code XORs **byte address bit 12 into bit 11**. The comment
  calls it "grey code of bits 11 and 12". This looks like DRAM bank
  interleaving **[I]**.
- CI4, CI8, VQ index maps, RGB332, Y8 **and YUV422** all use the 8 bpp tables
  **[X]**. (YUV422 is 16 bits per texel but goes through the 8-bit path. That's
  either a bug in the sample or a real quirk, and it's untested.) VQ index maps are
  tiled at **index map** size, not texel size **[X]**.
- **Gap [V]**: the swizzle is a permutation for every size from 1 to 1024 on each
  side *except* where the smaller side is 4 at 8 bpp or 2 at 16 bpp (36 of the
  sizes tested): there the stutter-step bits collide and texels overwrite each
  other. The demo never used them. ATI's own DirectDraw HAL handles these sizes
  differently and correctly. Use its rule, given in
  [rage-pro-3d-registers.md](rage-pro-3d-registers.md), instead of the function below.
- The demo tiles only the surface it loads, then registers every mip level
  as tiled **[X]**. Whether smaller mip levels were really stored tiled is open.

A C++ version for an emulator (texel address, byte offset from the map base):

```cpp
// From the tables in the SDK's Knight demo (Ati3dTile.cpp).
// lw, lh = log2 width/height; bpp = 8, 16 or 32; s, t = texel coordinates.
static u32 ragepro_tiled_offset(unsigned bpp, unsigned lw, unsigned lh, u32 s, u32 t)
{
	static constexpr u8 sbit8[10]  = { 0, 1, 3, 6, 8, 10, 12, 14, 16, 18 };
	static constexpr u8 tbit8[10]  = { 2, 4, 5, 7, 9, 11, 13, 15, 17, 19 };
	static constexpr u8 sbit16[10] = { 0, 1, 4, 6, 8, 10, 12, 14, 16, 18 };
	static constexpr u8 tbit16[10] = { 2, 3, 5, 7, 9, 11, 13, 15, 17, 19 };
	static constexpr u8 sbit32[10] = { 0, 2, 4, 6, 8, 10, 12, 14, 16, 18 };
	static constexpr u8 tbit32[10] = { 1, 3, 5, 7, 9, 11, 13, 15, 17, 19 };
	const u8 *sb = (bpp == 8) ? sbit8 : (bpp == 16) ? sbit16 : sbit32;
	const u8 *tb = (bpp == 8) ? tbit8 : (bpp == 16) ? tbit16 : tbit32;
	const unsigned side = std::min(lw, lh);
	u32 idx = 0;                                   // tiled texel index
	for (unsigned i = 0; i < side; i++)
		idx |= (BIT(s, i) << sb[i]) | (BIT(t, i) << tb[i]);
	if (lw > lh)
		idx |= (s >> side) << (2 * side);          // extra S bits, linear
	else if (lh > lw)
		idx |= (t >> side) << (2 * side);          // extra T bits, linear
	u32 offset = idx * (bpp / 8);
	const bool bank_xor = (bpp == 8)  ? (lw > 6 && lh > 5)
	                    : (bpp == 16) ? (lw > 5 && lh > 5)
	                    :               (lw > 5 && lh > 4);
	if (bank_xor)
		offset ^= BIT(offset, 12) << 11;
	return offset;
}
```

This gives the same dword addresses as the demo for all 325 sizes where the
demo's result is a permutation **[V]**. For the thin maps where the demo collides
(smaller side 4 at 8 bpp, 2 at 16 bpp), this function collides in the same way,
so don't trust it there.

## VQ textures (Rage Pro)

The formats were decoded from the SDK's sample textures, and the results look
right (the Mandrill and Knight dragon textures come out clean as RGB565, and
noisy as ARGB1555) **[V]**.

- **2×2 texel blocks**, one **8-bit index** per block, **256-entry codebook**
  **[S][X][V]**.
- A codebook entry is four 16-bit texels in the order **upper-left,
  upper-right, lower-left, lower-right** (`C3D_CODEBOOKENTRY`) **[S]**. The
  texels are **RGB565** **[V]**. That's 8 bytes per entry, 2 KB per codebook.
- The index map is row-major, `(width/2) × (height/2)` bytes **[X][V]**. It
  can also be tiled, using the 8 bpp rule at index map size **[X]**.
- The texture size registered with the CIF is the **decompressed** size: the
  Knight loader adds 1 to each log2 size "because CIF needs to know the size in
  post-palette texels" **[X]**.
- Mipmapped VQ textures share **one codebook across all levels** **[S]**. The
  smallest stored index map is 2×2 (4×4 texels). Smaller levels reuse it
  **[X]**.
- Ratio: 8:1 against 16 bpp (2 bits per texel) **[X]**.
- ATI's white paper says the codebook lookup RAM "can revert to texture
  cache memory if the graphics controller is not rendering from compressed
  textures", and that textures are cached compressed **[X]**. With a 4 KB cache
  and a 2 KB codebook, VQ may cost **half the texture cache** **[I]**. That
  matters only for timing.
- Composite rules: VQ is a "palette" format like CI8 (`C3D_ECI_TMAP_VQ` = 4)
  **[S]**. Which composite pairing rule applies to VQ isn't stated.

### The .VQT file format (for building test data)

There are two variants **[X][V]**:

| Offset | ATIVQCON / `vqlib.cpp` | Knight demo / `vqt.cpp` |
|--------|------------------------|-------------------------|
| 0 | `'0','t','q','v'` (reads as 'vqt0' little-endian) | same |
| 4 | height in **texels** | height of the **index map** |
| 8 | width in **texels** | width of the **index map** |
| 12 | bits 11:0 mip mask (bit 0 = base), 15:12 index bits (8), 16 colour 0 is chroma | 1 |
| 16 | 0 | 0 |
| 20 | codebook, 256 × 8 bytes | same |
| 2068 | index maps, base first, each level `max(w/2,2) × max(h/2,2)` | one index map |

`Mandrill.vqt` (128×128, ATIVQCON variant), `Dragon.vqt` (512×512 as a
256×256 index map), `ground1.vqt` and `sky.vqt` (128×512 index map, i.e. the
1024×256 skyline) are in the SDK. `ground1.vqt` has 8 bytes of unexplained
padding at the end.

## 2D/3D interaction, timing and other driver behaviour

- **2D and 3D are exclusive.** `ATI3DCIF_RenderBegin` "saves the state of the
  2D engine" and `RenderEnd` restores it, and doing a 2D operation between them
  is an error **[S]**. `ContextSetState` outside a begin/end pair also saves and
  restores 2D state **[S]**. So 3D state lives in registers that the 2D engine also
  uses: the mach64 3D engine is the 2D engine with 3D enabled **[I]**. An
  emulator should expect 2D register values (pitch/offset, scissors, pixel
  width) to be rewritten around every 3D block.
- The guide's "benefit threshold" numbers are for the driver path on the original
  3D RAGE: hardware wins above **~10 pixels per triangle** Gouraud and
  **~30 pixels** textured **[S]**. On the first two generations triangle setup is
  done on the host (no setup engine) **[S][I]**.
- Costs ATI quotes on hardware **[S]**: bilinear filtering ~20% frame rate,
  mipmapping <10%, fog cheaper than alpha blending, front-to-back Z rendering
  recommended (the Z test rejects early enough to save work).
- `RenderPrimList/Strip` return once the last primitive is "set up for
  rendering", not when it's drawn, so the hardware works concurrently
  **[S]**. Small batches give more CPU/GPU overlap for large triangles **[S]**.
- ATI recommends 2D fills to clear buffers, and 2D blits instead of flips at low
  resolutions **[S]**. Games may well do this, so the 2D engine's speed matters
  for 3D games too.
- `ATI3DCIF_LoadObject` uploads data to the frame buffer with bus-master DMA
  (`C3D_CAPS1_LOAD_OBJECT`) **[S]**.
- AGP (Rage Pro): ATI says it texture-maps straight from AGP memory ("execute"
  mode), with no copy into local memory, at AGP 2x with sideband and pipelining
  **[X]**. So texture fetch must allow AGP-aperture addresses **[I]**.
- `C3D_3DCIFINFO` reports the ASIC ID and revision, frame buffer base,
  off-screen heap and total RAM **[S]**. The header also has a DOS build of the CIF
  (`ATI3DCIF_DosInit`) **[S]**, so DOS games could drive the Rage through CIF
  as well.

## Knight demo alpha convention

The Knight demo blends its dragon wings and knight with source factor
**1−As** and destination factor **As** **[X]**. Its TGA textures store
**transparency** in alpha: in `Dragon.TGA` the solid body is alpha 0, the wing
membranes are mid-grey and the holes are 255 **[V]**.
So this is content, not a hardware alpha polarity inversion. Don't
"fix" it in an emulator.

## For PPDL

A Rage Pro pipeline description would key on roughly:

| Key (changes code) | Uniform (value only) |
|---|---|
| texture enable, primary format, primary filter (0–6), clamp S/T, tiled, palette type (CI4 hi/lo, CI8, VQ) | texture base addresses (11 levels), log2 sizes, chroma key colour |
| texel op (none / chroma key / alpha / alpha mask) | |
| composite enable, function, factor source (constant or alpha), secondary format/filter/clamp | composite factor (0–15), LOD bias |
| texture lighting mode, shade mode (solid / flat / smooth), specular enable | solid colour |
| fog enable vs. alpha blend factors (src, dst) | fog colour |
| Z mode, Z compare, dest alpha test enable, compare, write select | alpha reference |
| destination format, dither enable | surface offsets, pitches, scissor |
| perspective correction level (if it changes the arithmetic) | |

That's the same split as Rage 128 MISC_3D_STATE_CNTL, where code-shaping fields
sit beside values. Most of these fields will turn out to be packed
into SCALE_3D_CNTL, TEX_CNTL, ALPHA_TST_CNTL and Z_CNTL bits on the mach64
side **[I]**. Splitting key and uniform needs the register map, which the SDK lacks.

Points that matter for byte-exact output, all still unknown:

- the blend arithmetic (x/255, x/256 or shifts) and rounding;
- the composite blend `k/16` rounding;
- how the RAGE II engine steps its quadratic texture iterators (the driver's fit is
  known), and the Rage Pro's per-pixel divide precision;
- the dither matrix;
- how fog and modulate are computed (8-bit multiply, truncate?);
- how the LOD is computed from the stride (for the bias threshold).

## State of MAME

`atirage.cpp` emulates the mach64 VT, Rage II, Rage IIC, Rage II+ DVD and Rage
Pro (PCI ID 0x1002:0x4750 "GP") with **2D only**: no 3D, scaler-3D or setup
registers are handled **[MAME]**. Nothing in MAME currently instantiates
`ATI_RAGEPRO`. The iMac G3 uses the Rage IIC, and the Beige G3 and Gazelle use the Rage II.

## Open questions the SDK can't answer

Most of these are now answered in
[rage-pro-3d-registers.md](rage-pro-3d-registers.md), from ATI's 1998 Windows 9x
`ATI3DCIF.DLL` and `MACXDD32.DLL`. In short:

- The format, blend, compare and lighting enums are the raw hardware field values.
- The perspective levels are driver-side subdivision thresholds; the RAGE II's texture
  iterators are quadratic, the Rage Pro's presumably perspective-correct.
- Texture palettes are loaded through the DAC ports.
- VQ is an 8-bit texture plus two TEX_CNTL bits.
- The thin-map tiling gap is closed by the driver's own tiler.

The original list:

1. Register layout of every state above: SCALE_3D_CNTL, TEX_CNTL,
   TEX_SIZE_PITCH, TEX_0..10_OFF, ALPHA_TST_CNTL, Z_CNTL, the Rage Pro setup
   engine (VERTEX_n, ONE_OVER_AREA), and the Rage I/II gradient registers.
2. Whether the CIF enum numbers are the raw field values (pixel formats, blend
   factors, compare functions, filters).
3. What the 10 perspective levels set in hardware.
4. Where the texture palette lives (DAC LUT or a separate texture LUT), and how
   flag 0x40 maps to hardware.
5. How the VQ codebook is loaded (and whether it really uses the texture cache).
6. How tiling is flagged per texture, and how mip levels and thin maps are laid out when tiled.
7. How the driver handles texture coordinates above about 10.0.
8. What `ENHANCED_COLOR_RANGE_EN` does.
9. Fog on Rage I/II: same per-vertex alpha mechanism?
10. The Z test and alpha test order, and where the chroma key compares
    relative to compositing.
