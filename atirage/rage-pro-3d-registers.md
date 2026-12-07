# 3D RAGE / RAGE II / RAGE PRO: 3D registers, from ATI's 1998 Windows 9x driver

These notes come from disassembling the ATI3DCIF implementation and the DirectDraw HAL in
ATI's June 1998 Windows 95/98 driver set ("ati524", the 1998 omnibus release). They pair
with [rage-pro-3dcif-sdk.md](rage-pro-3dcif-sdk.md), which describes the API. This file
says what the driver writes to the chip for each part of that API.

The **Rage Pro** path is covered in detail, including its setup engine. The **RAGE II**
triangle path (software setup into the 2D engine's trapezoid registers plus the
gradient registers in block 0 at 0x340 and up) is decoded and checked against a
running copy of the driver code; see [RAGE II and 3D RAGE triangle path](#rage-ii-and-3d-rage-triangle-path).
The **3D RAGE (GT)** uses the same registers, and only its differences are listed.

Most [V] results come from a small harness that loads the DLL into a 32-bit Linux
process, stubs its imports, forces bus-master mode and logs every register write in
order (the `cifrun` package that comes with these notes).

## Source tags

| Tag | Meaning |
|-----|---------|
| **[C]** | Disassembly of `ATI3DCIF.DLL` **4.10.2690** (`WIN9X\ATI3DCIF.DL_`, built from `Q:\DRV\ATI3DCIF\SRC`). Addresses like `@1000xxxx` are where in that DLL to look. |
| **[DD]** | Disassembly of `MACXDD32.DLL` **4.10.2359** (`WIN9X\MACXDD32.DL_`), the 32-bit DirectDraw HAL. |
| **[V]** | Checked in this session by running a port of the driver code. |
| **[N]** | Register **name** recalled from ATI's mach64 / Rage Pro register guides. The offset and behaviour come from the driver, but the name hasn't been checked against a copy of the guide. Where no name is given, none was recalled with enough confidence. |
| **[I]** | Inference. Plausible, unverified. |
| **[S]** | The SDK documents (see the other file). |

"Driver writes X" doesn't always mean "hardware requires X". The [I] tags mark where
that gap matters.

## Register addressing

The driver gets the register base from the display driver. It keeps a pointer to
**block 0 − 0x400**, which is the start of block 1 **[C]** (`@10011179`). So in this
DLL:

- a **block 1** register at offset `R` is at `ptr + R`;
- a **block 0** register at offset `R` (the normal mach64 register file, e.g. GUI_STAT
  at 0x338) is at `ptr + 0x400 + R`.

GUI_STAT (block 0 0x338) is polled at `ptr + 0x738`. Bit 0 is engine busy and bits
23:16 the number of free FIFO entries **[C]**, which matches MAME's `GUI_STAT` **[MAME]**.

Register writes use a dword **index**: block 0 is index `R/4 + 0x100` and block 1 is
`R/4` in the direct (MMIO) path. The bus-master path swaps the two (index XOR 0x100),
see below **[C]**. This file always gives **"block 0 + offset"** or **"block 1 +
offset"** to avoid confusion.

### Bus-master register stream (Rage Pro and later)

With bus mastering on (chip class ≥ 0x202, registry and driver permitting), the driver
does not write registers. It builds a command buffer in system memory **[C]**
(`@10001330`, `@10002f40`):

```
header = ((count - 1) << 16) | index      ; index: 0x000-0x0FF = block 0, 0x100-0x1FF = block 1
data[0] ... data[count-1]                  ; written to index, index+1, ...
```

For example, `0x0000007F` + one dword writes SCALE_3D_CNTL (block 0 + 0x1FC), and
`0x000701B7` + 8 dwords writes block 1 + 0x2DC to block 1 + 0x2F8.

The buffer is described by 16-byte descriptors, and bit 31 of the descriptor's third
dword marks the end of the list **[C]** (`@1000d9e5`). The driver checks progress by
reading block 1 + 0x1B8 (descriptor pointer, low 4 bits masked) and block 1 + 0x18C
bit 28 **[C]** (`@1000d903`). The DMA is started through a callback into the display
driver, not from this DLL **[C]**, and DP_SRC is set to 0x505 just before **[C]**. So
the registers that start the DMA are in the display driver, which hasn't been examined.

This is the Rage Pro's answer to the Rage 128's CCE Type-0 packets. It has the same
idea (header + consecutive registers) but a different header layout.

## Chip classes

`ATI3DCIF_Init` gets a 0x5C-byte info block from the display driver through
`ExtEscape(0x73F0)` **[C]**. It holds the chip ID (+0x34) and an ATI class code (+0x30).

| Class | Renderer the DLL creates |
|-------|--------------------------|
| 0x100 | 3D RAGE (GT) class, vtable 0x10025070 |
| 0x2xx, 0x12xx | RAGE II class, vtable 0x100252C0 |
| 0x3xx | RAGE II class, or a variant (vtable 0x10025900) when block 0 + 0x74 bits 7:4 = 1 |
| 0x4xx, 0x13xx | **RAGE PRO** class, vtable 0x10025AE8 |

Details **[C]**:

- 0x1000 is added for classes 0x203–0x205 and 0x305–0x308.
- Classes 0x305–0x308 are rewritten to 0x405 at init, so they get the Rage Pro path.
- Chip ID 0x4741 is forced to class 0x202.
- Z mode and Z compare return `C3D_EC_CHIPCAPABILITY` below class 0x201. The trilinear
  filter returns `C3D_EC_NOTIMPYET` below 0x401.

Which products these classes are isn't stated. 0x4xx is the Rage Pro family **[I]**.

Registry/INI knobs the DLL reads: `u32TexPerspLevel` (default 3), `u32Quad2Linear`
(default 30), `u32SubDivide` (default 60), `eBMMode`, `u32BMChunkStart`, `u32BMOp`,
`TexTiling` (under `SOFTWARE\ATI Technologies\DDHAL`), `u32FibMask`, and a special case
for `MECH2.EXE` **[C]**.

## SCALE_3D_CNTL: block 0 + 0x1FC [N]

All chips use it. The shadow copy is at renderer +0x50 **[C]**.

| Bits | Meaning | Source |
|------|---------|--------|
| 1, 3 | Dither mode set by undocumented render state 37: value 0 sets bit 1; 1 clears both; 2 sets bit 3 | [C] `@10008360` |
| 2 | Dither enable (`C3D_ERS_DITHER_EN`). The driver forces it off when the destination pixel width code is ≥ 5 (24/32 bpp) | [C] `@10008210` |
| 5 | 3D RAGE (GT) only: set unless the mag filter is bilinear and the min filter isn't point | [C] `@100011bf`, `@1000128e` |
| 7:6 | 3D function: **2 = texture mapping**, **3 = shading only** (untextured), 0 = off (shade mode NONE). The scaler value (1) isn't used here | [C] `@10002bf0` |
| 8 | Undocumented render state 38 (Rage Pro method) | [C] `@100147a0` |
| 9 | Set when compositing is on (Rage Pro). The RAGE II class has it set in every state captured (default 0x020002CF), the 3D RAGE and Rage Pro classes don't (0x020000CF); meaning on the RAGE II unknown | [C] `@10012683`, [V] |
| 10 | `C3D_ERS_ENHANCED_COLOR_RANGE_EN` | [C] `@100095d0` |
| 12:11 | Alpha/fog mode: **0 = off, 1 = alpha blend, 2 = fog** | [C] `@10001b50`, `@10016400` |
| 18:16 | Source blend factor: **raw `C3D_EASRC` value** (0 zero, 1 one, 2 Cd, 3 1−Cd, 4 As, 5 1−As, 6 Ad, 7 1−Ad) | [C] `@10007470` (identity table) |
| 21:19 | Destination blend factor: **raw `C3D_EADST` value** | [C] `@10007a50` (identity table) |
| 23:22 | Texture lighting: **raw `C3D_ETLIGHT`** (0 none, 1 modulate, 2 alpha decal) | [C] `@10006d65` |
| 24 | RAGE II class: set while the bound texture has a single level, clear for a mipmapped texture, in every filter mode | [V] |
| 25 | Magnification filter: 1 = bilinear | [C] `@1000aea0` |
| 27:26 | Minification filter: 0 point, 1 nearest-in-two-mips ("MIPLIN"), 2 bilinear, 3 trilinear | [C] `@1000ad50` |
| 28 | Texel alpha mask (`C3D_ETEXOP_ALPHA_MASK`) | [C] `@1000b120` |
| 29 | Cleared for ALPHA_MASK | [C] `@1000736d` |
| 30 | Texel alpha goes to the blender (`C3D_ETEXOP_ALPHA` and `ALPHA_MASK`) | [C] `@1000b010` |

### How the API states map onto it

**Alpha blend mode [C]:** after a change to the blend factors, the driver programs
alpha/fog mode 1 unless the factors are exactly ONE/ZERO, which gives mode 0. This
happens only while an internal flag at renderer +0x1200 is set; when it's clear, the
mode is 0. What sets that flag isn't traced yet. The SDK's
claim that "ONE/ZERO removes the blender from the pipe" is therefore literally a
register setting.

**Fog [C]:** fog is not a separate unit. Turning fog on forces the source factor to
4 (As) and the destination factor to 5 (1−As), and sets alpha/fog mode 2
(`@10007ca0`). The fog colour goes to **DP_FRGD_CLR** (block 0 + 0x2C4) **[C]**
(`C3D_ERS_FG_CLR` handler). So fog is "blend the shaded pixel with the constant
foreground colour, using interpolated vertex alpha", which explains why fog and alpha
blending are mutually exclusive **[I]**.

**Filters [C]:** the CIF filter enum maps to minification/magnification like this
(`@100071c0`, table at 0x1000729C):

| `C3D_ETFILT` | Min (bits 27:26) | Mag (bit 25) |
|---|---|---|
| 0 MINPNT_MAGPNT | 0 | 0 |
| 1 MINPNT_MAG2BY2 | **2** | 1 |
| 2 MIN2BY2_MAG2BY2 | 2 | 1 |
| 3 MIPLIN_MAGPNT | 1 | 0 |
| 4 MIPLIN_MAG2BY2 | 1 | 1 |
| 5 MIPTRI_MAG2BY2 (Rage Pro only) | 3 | 1 |
| 6 MIN2BY2_MAGPNT | 2 | 0 |

Modes 1 and 2 program the same registers. The driver never asks for point
minification with bilinear magnification through this table.

On the RAGE II class the harness gives these final SCALE_3D_CNTL bits 27:24 **[V]**
(single-level texture / mipmapped texture): mode 0 → 0x1 / 0x0, modes 1, 2 and 6 →
0xB / 0xA, mode 3 → 0x5 / 0x4, mode 4 → 0x7 / 0x6, mode 5 → `C3D_EC_NOTIMPYET`. So on
the RAGE II, **mode 6 also turns on bilinear magnification**, which fits the SDK's "GT
supports 2×2 MIN only if 2×2 MAG is turned on" **[S]**. A fresh context, before any
filter state is set, has bits 27:24 = 0x3 (or 0x2): point minification with bilinear
magnification, the one combination the table never produces **[V]**. Modes 3 and 4 are
programmed even for a single-level texture; the SDK readme says that hangs the chip.

On the **3D RAGE (GT)** class, textures whose pixel-width code is 6 (ARGB8888) or 15
(ARGB4444) get point filtering regardless of the requested mode **[C]** (`@10001156`).
So the GT can't filter those formats **[I]**.

**Texel ops [C]** (`@100072c0`):

| Op | Chroma key | Alpha to blender (bit 30) | Alpha mask (bit 28) |
|----|-----------|---------------------------|---------------------|
| none | off | off | off |
| chroma key | on | off | off |
| alpha | off | on | off |
| alpha mask | off | on | on (and bit 29 cleared) |

## Destination, Z and pixel formats

**DP_PIX_WIDTH** (block 0 + 0x2D0) **[C]**:

- bits 3:0 = destination pixel width, the **raw `C3D_EPIXFMT` code** (3 ARGB1555,
  4 RGB565, 6 ARGB8888, 7 RGB332, 8 Y8, 11 YUV422).
- bits 31:28 = **texel format, the raw `C3D_ETEXFMT` code**, except that CI4 (1) is
  written as CI8 (2) (`@10010200`).
- The Rage Pro composite-select path also writes bits 7:4 with one of its arguments,
  probably the secondary texture's format (`@10014423`) **[I]**.

**This settles that the CIF pixel and texel format numbers are the hardware codes.**

**Z_OFF_PITCH** (block 0 + 0x148) **[N][C]**: bits 20:0 = byte offset / 8, bits 31:22 =
pitch in pixels / 8 (the same layout as DST_OFF_PITCH) (`@1000b7b0`).

**Z_CNTL** (block 0 + 0x14C) **[N][C]**:

- bit 0 = Z test enable;
- bits 6:4 = compare function, the **raw `C3D_EZCMP`** (0 never … 7 always);
- bit 8 = Z write enable.

`C3D_EZMODE` OFF clears both enables, TESTON sets only bit 0, and TESTON_WRITEZ sets
bits 0 and 8 (`@10008de0`). Bit 1 is set by another method (`@1000bde0`, vtable +0xC4)
whose purpose isn't known.

The draw surface goes to DST_OFF_PITCH (block 0 + 0x100). Viewport and scissor go to
SC_LEFT_RIGHT / SC_TOP_BOTTOM (block 0 + 0x2A8 / 0x2B4) **[C]**.

## Texture registers

**TEX_SIZE_PITCH** (block 0 + 0x370) **[N][C]**. The shadow is at renderer +0x98
(`@10001749`, `@10014390`).

| Bits | Meaning |
|------|---------|
| 3:0 | log2 width of the primary texture (also its pitch) |
| 7:4 | log2 of the larger of width and height |
| 11:8 | log2 height |
| 15:12 | written by Rage Pro method +0x64 (unused by the CIF API) |
| 19:16, 23:20, 27:24 | the same three fields for the **secondary (composite) texture** (Rage Pro) |

For VQ textures these are the decompressed sizes. The SDK says so and the driver code
agrees.

**TEX_n_OFF**, n = 0…10 (block 0 + 0x1C0 … 0x1E8) **[N][C]**: one byte offset per mip
level, 25 bits (`& 0x1FFFFFF`) (`@100017a1`). Unused levels are filled with the
smallest real level, as the SDK samples do. The Rage Pro composite path writes a 24-bit
value to **block 0 + 0x378** **[C]** (`@1001459d`), which is probably the
secondary texture's offset **[I]**. The secondary texture has no mip chain.

### TEX_CNTL: block 0 + 0x374, Rage Pro only [N][C]

The shadow is at renderer +0x1210.

| Bits | Meaning (CIF state or vtable method) | Source |
|------|--------------------------------------|--------|
| 3:0 | **LOD bias** (`C3D_ERS_LOD_BIAS_LEVEL`, 0–15) | `@10013810` |
| 7:4 | **Composite blend factor** (0–15) | `@10012e70` |
| 8 | Composite enable (set together with bit 31) | `@10012530` |
| 10:9 | **Composite function** (raw `C3D_ETEXCOMPFCN`: 0 blend, 1 modulate, 2 add-specular) | `@10012d60` |
| 11 | Set by method +0x3C, called from the composite filter logic | `@10012b00` |
| 12 | Method +0x40, not called by the CIF | `@10012f80` |
| 13 | **Composite factor taken from the secondary texel's alpha** (`COMPOSITE_FACTOR_ALPHA` / `bAlphaBlend`) | `@10013090` |
| 14, 15 | **Texture is tiled**. Both bits are set from one flag (`C3D_TMAP.eTexTiling`, after the HAL tiles the surface) | `@100132b0` |
| 17 | **Clamp S** (`C3D_TMAP.bClampS`) | `@100133d0` |
| 18 | **Clamp T** (`bClampT`) | `@100134e0` |
| 19 | Method +0x4C | `@100131a0` |
| 20 | Cleared when a palette is selected | `@10014181` |
| 21, 22 | **VQ texture**. Both bits are set from one flag when the texture's palette is a VQ codebook | `@10013f70` |
| 23 | Set before a palette or 8-bit texture change; looks like a texture cache flush | `@100140b2`, `@100141fc` |
| 28, 29 | Methods +0x58 / +0x5C, not called by the CIF | |
| 30 | Set when the primary texture isn't an 8-bit format (not CI8/CI4/RGB332) | `@1001426f` |
| 31 | Composite enable (with bit 8) | `@10012530` |

Two things follow from this **[C]**:

- **VQ is programmed as an 8-bit texture.** When the selected palette is a VQ codebook,
  the driver changes the texture's format to CI8 (2) and sets TEX_CNTL bits 21 and 22.
  The codebook is loaded the same way as a palette (below).
- **Tiling is done by the DirectDraw HAL, not the CIF.** `C3D_TMAP.eTexTiling` = ON/OFF
  makes the CIF call `MACXDD32!GetDDHInfo` command 2/3 to convert each level's surface
  to or from tiled layout, and then the CIF sets bits 14 and 15.

### Texture palette (and VQ codebook) loading [C]

The texture palette is loaded **through the DAC palette ports** at block 0 + 0xC0
(`@1000c990`, `@1000ce30`):

- write index at +0xC0, then three data bytes at +0xC1;
- around the load, DAC_CNTL (block 0 + 0xC4) is saved, then **bit 8 set and bit 11
  cleared**, then restored;
- one byte is also written to DAC_CNTL bits 31:24.

So the texture lookup table is reached through the DAC, which explains the SDK's
warning that loading texture palettes "may cause visual artifacts on the screen".
Whether the texture uses a second bank selected by those DAC_CNTL bits, or the display
palette itself, isn't settled **[I]**. The data byte order in the code is byte 2, byte 1,
byte 0 of each stored entry.

Entries flagged `C3D_NO_LOAD_PALETTE_ENTRY` are skipped. A copy of the palette is kept in the driver.

### Chroma key [C]

The key goes to **CLR_CMP_CLR** (block 0 + 0x300) and the enable to **CLR_CMP_CNTL**
(block 0 + 0x308) (`@1000b230`, `@1000b350`):

- **on**: compare function bits 2:0 = **5**, plus bit 25 (compare source = 3D texel)
  **[I for the meaning of 25]**;
- **off**: bits 2:0 = 0.

On the Rage Pro the key is converted to the **texel's own format** at `TextureReg` time,
with the alpha bits left 0 (`@10005e39`):

| Format | Key |
|--------|-----|
| RGB565 | rrrrrggggggbbbbb |
| ARGB1555 | 0rrrrrgggggbbbbb |
| ARGB4444 | 0000rrrrggggbbbb |
| ARGB8888 | 0x00RRGGBB |
| RGB332 | rrrgggbb |
| CI4 / CI8 | the palette is searched for the key colour and the **index** is used (CI4: the index repeated in both nibbles). If no entry matches, keying is silently disabled for that texture |

On older chips the key is stored as ARGB8888.

## Rage Pro setup engine (block 1)

For triangles, the driver fills a staging buffer and sends it as one burst. It reads
them per vertex from its own vertex copies. The layout is **grouped by attribute
across the three vertices**, not by vertex **[C]** (`@1001d2c0`, `@1001dce0`–`@1001e390`):

| Block 1 offset | Contents (v1, v2, v3 = the three vertices) | Format |
|----------------|---------------------------------------------|--------|
| 0x2A0–0x2A8 | v3 secondary S, T, W | IEEE float |
| 0x2AC–0x2B4 | v1 S, T, W | float. **S = s/w and T = t/w of the CIF vertex** (so the plain texture coordinate, 1.0 = one map width), **W = the CIF w** (1/w in eye terms) [V] |
| 0x2B8–0x2C0 | v2 S, T, W | float |
| 0x2C4–0x2CC | v3 S, T, W | float |
| 0x2D0–0x2D8 | v1, v2, v3 specular colour | packed ARGB8888 (the vertex's 32-bit specular dword) |
| 0x2DC–0x2E4 | v1, v2, v3 Z | **16.16 fixed** (see below) |
| 0x2E8–0x2F0 | v1, v2, v3 diffuse colour | packed ARGB8888 |
| 0x2F4–0x2FC | v1, v2, v3 X_Y | X in bits 31:16, Y in 15:0, each **signed 14.2 fixed** |
| 0x300 | **ONE_OVER_AREA** [N] | float = 1/(2·area) in pixel units, signed. Written **last**: this write starts the triangle |
| 0x328–0x33C | v1 and v2 secondary S, T, W | float |

Details **[C]**:

- **X/Y** are converted by adding 1.5·2⁵⁰ (the double at 0x10025C40) and taking the low
  32 bits of the result. That rounds to the nearest quarter pixel, so they have
  **2 fractional bits**. The area the driver checks is the integer cross product of
  these 14.2 coordinates, and ONE_OVER_AREA = 16 / that product, i.e. 1/(2A).
- **Z** is converted the same way with 1.5·2³⁶, so it's 16.16 fixed point. Before that
  it's multiplied by a driver scale factor, which one path sets to 65535.0
  (`@10016870`). Which vertex types use that scale isn't confirmed. With `C3D_VTCF`
  vertices the scale is 1: z = 0, 32768, 65535 went out as 0x00000000, 0x80000000,
  0xFFFF0000 **[V]**.
- **Checked [V]** with the harness (class 0x401, chip 0x4750): the triangle (100,100),
  (200,120), (140,200) goes out as X_Y 0x01900190, 0x032001E0, 0x02300320 (no +1
  bias, unlike the RAGE II path) and ONE_OVER_AREA 0x38E3F389 = 1.0869565e-4 =
  16/147200. Diffuse colours go out as packed ARGB (red vertex 0xFFFF0000), and the
  specular slots carry 0xFF000000 when specular is off. A W ratio of 4 at
  perspective level 3 is sent as **one** triangle, so the Rage Pro path **didn't
  subdivide** where the RAGE II path splits into 7.
- **Zero-area triangles** (product 0) are dropped before anything is sent. This is the
  SDK's "triangles that don't cover a pixel centre cost setup time" in practice.
- **Partial updates**: when only some attributes change, the driver sends shorter
  bursts: 8 registers from 0x2DC (Z, colour, X_Y v1/v2), 5 from 0x2E8 (colour,
  X_Y v1/v2), or 2 from 0x2F4. Then v3's X_Y (0x2FC) and ONE_OVER_AREA (0x300) go
  as single writes. So **writing 0x2FC and then 0x300 is the minimum to draw a
  triangle** that shares the previous attributes **[I]**.
- **Flat shading** uses SETUP_CNTL (below). The driver puts the provoking colour in the
  v1 slot. In "solid" mode it substitutes a fake vertex carrying the solid colour.
- **Texture coordinates** are rebased in the driver before sending (it subtracts an
  integer from S, T of all three vertices when they exceed a threshold) (`@1001d8ec`).
  This is the "texture coordinates above ~10 need driver work" note in the SDK: the
  hardware's S/T range is limited **[I]**.

The point and line paths use other registers too, including block 1 + 0x254 and
computed burst headers, followed by the same ONE_OVER_AREA write (`@10015600`). Not
decoded yet.

Whether block 1 also has a per-vertex window (VERTEX_1_S…VERTEX_1_X_Y and so on, which
a block 1 + 0x240 base would suggest) and how it relates to the per-attribute window at
0x2A0 is open.

**SETUP_CNTL** (block 1 + 0x304) **[N][C]** (`@10014a10`):

- bit 3 set = flat colour (one vertex's colour for the whole triangle), set for FLAT
  and SOLID shading;
- bits 4 and 5 are cleared in every mode;
- smooth shading clears bit 3.

Captured values **[V]**: 0x44 for smooth shading, 0x4C for flat. In flat mode the v1
colour slot carries the **last** vertex's colour (0xFF0000FF for a red/green/blue
triangle) and the other two slots are zero.

## Perspective correction

`C3D_ERS_TMAP_PERSP_COR` doesn't touch a register **[C]** (`@10007070`). It picks a
threshold that the driver's triangle code compares a W ratio against:

| Level | 0 | 1 | 2 | 3 (default) | 4 | 5 | 6 | 7 | 8 | 9 |
|-------|---|---|---|---|---|---|---|---|---|---|
| Threshold | no correction | 1.9 | 1.7 | 1.5 | 1.4 | 1.3 | 1.2 | 1.15 | 1.1 | 1.05 |

The registry knobs `u32SubDivide` and `u32Quad2Linear` belong to the same mechanism.

What a level does depends on the chip class **[V]**:

- **Rage Pro**: per-vertex S, T, W floats go to the setup engine, and the test
  triangle (W ratio 4, level 3) was sent whole, so the hardware must do the
  perspective divide **[I]**.
- **RAGE II**: the texture iterators are **quadratic** (see
  [Texture iterators](#texture-iterators-quadratic)). Level 0, or a triangle whose
  three W values are equal, gives affine setup (second-order terms zero, per-vertex
  s/w and t/w interpolated linearly). Otherwise the driver fits a quadratic to the
  perspective-correct coordinates, and **subdivides** the triangle when the W ratio
  is above the level's threshold.
- **3D RAGE**: the same registers as the RAGE II; the subdivision code is at
  `@10004938` **[C]**.

RAGE II pieces per triangle **[V]** (a triangle about 100 pixels across, W of the
third vertex = ratio, the other two 1). Each piece is one set of iterator writes:

| Level \ W ratio | 1.0–1.05 | 1.1 | 1.25 | 1.5 | 2 | 3 | 4 | 8 |
|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 |
| 1 | 1 | 1 | 1 | 1 | 3 | 3 | 5 | 7 |
| 3 | 1 | 1 | 1 | 1 | 3 | 5 | 7 | 9 |
| 6 | 1 | 1 | 3 | 5 | 7 | 11 | 13 | 19 |
| 9 | 1 | 3 | 7 | 13 | 21 | 33 | 43 | 67 |

Every row is consistent with splitting once the ratio exceeds the level's threshold. The
count grows slightly with screen size, and a triangle about 25 pixels across was
never split at any level. The split pattern itself wasn't decoded; for emulation it
doesn't matter, because the pieces arrive as ordinary triangles.

## ALPHA_TST_CNTL: block 0 + 0x150, Rage Pro [N][C]

Despite the name, it also holds the specular enable.

| Bits | Meaning |
|------|---------|
| 0 | Alpha test enable (`C3D_ERS_ALPHA_DST_TEST_ENABLE`) |
| 6:4 | Compare function, the raw `C3D_EACMP` (same codes as Z) |
| 10:8 | Alpha write select, the raw `C3D_EASEL` (0 zero, 1 0xFF, 4 As, 5 1−As, 6 Ad, 7 1−Ad). Values 2 and 3 become 0 |
| 12 | Method +0x78, not called by the CIF |
| 23:16 | Reference alpha (`C3D_ERS_ALPHA_DST_REFERENCE`) |
| 31 | **Specular enable** (`C3D_ERS_SPECULAR_EN`) |

Sources: `@10013a20`–`@10013e60`, `@10014690`.

## Texture tiling: the driver's own swizzle

`MACXDD32.DLL` has the tiler the Windows driver itself uses (`@b00b3d80`), with the same
S/T bit tables as the SDK's Knight demo **[DD]**. It differs from the demo **only for
thin maps**, and those are exactly where the demo's tiler broke **[V]**:

- For all 315 sizes where the demo's result was a valid permutation, the two give the
  same addresses **[V]**.
- For the 36 thin sizes where the demo's texels overwrote each other (narrow side
  4 texels at 8 bpp, or 2 at 16 bpp), the driver gives a valid layout **[V]**.
- For 8 bpp maps one texel high, the driver's layout leaves gaps and goes past the
  w × h footprint. That's harmless if the surface is padded, but an emulator should
  use the same rule. The SDK demo differs from the driver there **[V]**.

Closed form of the driver rule, checked against a port of the driver routine for every
size from 1×1 to 1024×1024 at 8, 16 and 32 bpp **[V]**:

```cpp
// Rage Pro tiled texture: byte offset of texel (s, t) from the level's base.
// bytes = 1, 2 or 4; lw, lh = log2 width/height.
static u32 ragepro_tiled_offset(unsigned bytes, unsigned lw, unsigned lh, u32 s, u32 t)
{
	static constexpr u8 sb[3][10] = {
		{ 0, 1, 3, 6, 8, 10, 12, 14, 16, 18 },   // 8 bpp
		{ 0, 1, 4, 6, 8, 10, 12, 14, 16, 18 },   // 16 bpp
		{ 0, 2, 4, 6, 8, 10, 12, 14, 16, 18 } }; // 32 bpp
	static constexpr u8 tb[3][10] = {
		{ 2, 4, 5, 7, 9, 11, 13, 15, 17, 19 },
		{ 2, 3, 5, 7, 9, 11, 13, 15, 17, 19 },
		{ 1, 3, 5, 7, 9, 11, 13, 15, 17, 19 } };
	const unsigned f = (bytes == 1) ? 0 : (bytes == 2) ? 1 : 2;
	const unsigned side = std::min(lw, lh);
	u32 idx = 0;
	if (lw > lh)
	{
		// wide: S bits through the table (more of them for thin 8/16 bpp maps), rest of S linear
		unsigned ks = side;
		if (bytes == 1 && side < 3) ks = std::min(lw, 3U);
		if (bytes == 2 && side < 2) ks = std::min(lw, 2U);
		for (unsigned i = 0; i < ks; i++)   idx |= BIT(s, i) << sb[f][i];
		for (unsigned i = 0; i < side; i++) idx |= BIT(t, i) << tb[f][i];
		idx |= (s >> ks) << (ks + lh);
	}
	else
	{
		// square or tall: the top T bit of the square and everything above it are linear
		const unsigned kt = side ? side - 1 : 0;
		for (unsigned i = 0; i < side; i++) idx |= BIT(s, i) << sb[f][i];
		for (unsigned i = 0; i < kt; i++)   idx |= BIT(t, i) << tb[f][i];
		idx |= (t >> kt) << (kt + lw);
	}
	u32 offset = idx * bytes;
	const bool bank_xor = (bytes == 1) ? (lw > 6 && lh > 5)
	                    : (bytes == 2) ? (lw > 5 && lh > 5)
	                    :                (lw > 5 && lh > 4);
	if (bank_xor)
		offset ^= BIT(offset, 12) << 11;
	return offset;
}
```

8-bit formats (CI4, CI8, RGB332, Y8) and VQ index maps use the 8 bpp rule. The driver
picks the table by bytes per pixel, so YUV422 would use the **16 bpp** rule. The SDK
demo's 8-bit grouping of YUV422 was a sample-code quirk **[DD][I]**.

## Corrections to the SDK notes

| SDK-notes statement | What the driver shows |
|---|---|
| CIF enum numbers "very likely" hardware codes [I] | **Confirmed** for pixel and texel formats, blend factors, compare functions, alpha write select, texture lighting and composite function [C] |
| Perspective levels "must be modelled to match a real card" [I] | Levels are **driver-side subdivision thresholds**, not a hardware mode [C]. Within a piece the RAGE II iterates a quadratic [V]; the Rage Pro gets per-vertex S, T, W and wasn't subdivided in the test [V], so it presumably divides per pixel [I] |
| Texture palette "may share the DAC palette RAM" [I] | Loaded **through the DAC ports**, with DAC_CNTL bits 8/11 changed around the load [C]. Whether it's a separate bank is still open |
| VQ "may cost half the texture cache" [I] | Still open. VQ is programmed as an 8-bit texture plus TEX_CNTL bits 21/22, and the codebook goes through the palette path [C] |
| Tiling layout for thin maps unknown | Settled by the driver's tiler [DD][V] |
| Fog "uses the alpha path" [I] | Confirmed: fog is blend mode 2 with As / 1−As and DP_FRGD_CLR as the fog colour [C] |

## RAGE II and 3D RAGE triangle path

The RAGE II class (vtable 0x100252C0) has no setup engine. Its triangle routine
(`@1000b480`, emitter `@1001bd30`) does the setup in software and writes the 2D
engine's **trapezoid registers** plus a bank of **gradient registers**. Everything in
this section was captured with the harness (class 0x202, chip 0x4755) and is **[V]**
for what the driver writes. Register names are **[N]**: recalled from the mach64 GT-B
register lists and not checked against a copy, but every one fits the captured
layout. How the hardware *uses* the values is **[I]**
unless stated.

### Vertex conversion

- Vertices are sorted by Y (top first). Call them v0, v1, v2.
- X and Y are rounded to the nearest quarter pixel with the 1.5·2⁵⁰ add (round to
  nearest even), then **1 is added**: `xq = round(4x) + 1`, `yq = round(4y) + 1`.
  The pixel row and column of a point are `yq >> 2` and `xq >> 2`. So a vertex at
  y = 100.0 starts on row 100, and one at y = 100.75 on row 101.
- `dx` and `dy` below are differences of these quarter-pixel values.
- Zero-area triangles are dropped. The sign of the area picks the fill direction.

### Edge and trapezoid registers

| Offset | Name [N] | Value |
|--------|----------|-------|
| 0x120 | DST_BRES_LNTH | **Kick.** Bit 31 (LINE_DIS) set, bits 26:16 = trail edge start X, bit 15 = DRAW_TRAP, bits 14:0 = number of rows. Writing it draws a trapezoid |
| 0x124 | DST_BRES_ERR | lead edge error term (formula below) |
| 0x128 | DST_BRES_INC | lead edge `4·abs(dx)` |
| 0x12C | DST_BRES_DEC | lead edge `−4·dy` |
| 0x130 | DST_CNTL | 0x8822, plus bit 0 = lead edge goes right, bit 13 = trail edge goes right, bit 14 = fill left to right |
| 0x134 | DST_Y_X | start X in bits 31:16, start row in bits 15:0 |
| 0x138 | TRAIL_BRES_ERR | trail edge error term |
| 0x13C | TRAIL_BRES_INC | trail edge `4·abs(dx)` |
| 0x140 | TRAIL_BRES_DEC | trail edge `−4·dy` |
| 0x194 | LEAD_BRES_LNTH | written as 0 before each triangle (the driver reads it from a global nothing sets) |

DST_CNTL's fixed bits are 1 (DST_Y_DIR, top to bottom), 5 (DST_LAST_PEL), 11
(DST_BRES_SIGN) and 15 (TRAIL_BRES_SIGN) **[N]**. Bits 13 and 14 are TRAIL_X_DIR and
TRAP_FILL_DIR **[N]**.

The lead edge is v0→v2 (the long edge). A triangle is drawn as **two trapezoids**:

1. trail edge v0→v1, rows `(yq1>>2) − (yq0>>2)`, trail start X = start X of v0;
2. DST_CNTL, TRAIL_BRES_ERR/INC/DEC rewritten for the trail edge v1→v2, then a second
   kick with rows `(yq2>>2) − (yq1>>2)` and trail start X from v1.

The lead edge is not rewritten for the second trapezoid, so the hardware carries its
X and error term on **[I]**. A trapezoid with zero rows isn't sent (a flat-top or
flat-bottom triangle gets one kick).

**Start X** (DST_Y_X and both trail start X fields) is `xq >> 2` of the edge's upper
vertex when filling left to right, and **`(xq >> 2) − 1`** when filling right to left.
This held for all 300 random triangles tried.

**Error terms**, for an edge from (x0, y0) to (x1, y1) in quarter pixels (x0, y0 the
upper end, before the `>> 2`):

```
dx = x1 − x0,  dy = y1 − y0
ERR = |dx|·(3 − (y0 & 3)) − dy·(3 − (x0 & 3))          if dx ≥ 0
ERR = |dx|·(3 − (y0 & 3)) − dy·((x0 & 3) + 1) + 1      if dx < 0
INC = 4·|dx|,  DEC = −4·dy
```

This fits all 891 edges of the 300 triangles exactly. INC and DEC have the same form
for X-major and Y-major edges, so the engine is a per-row X stepper rather than a
classic major/minor Bresenham **[I]**.

**How the engine steps.** The 3D RAGE class (0x100) sends the same registers, but
pre-steps both edges in software before the kick. On all 300 triangles its values
match this rule applied to the RAGE II values:

```
while (err > 0) { x += direction; err += DEC; }
```

The RAGE II leaves that to the hardware, so the rule is very likely the engine's own
step condition (strictly greater than zero) **[I]**. The per-row update (add INC, then
step) is the obvious reading but isn't shown by the driver **[I]**.

Worked example, (100,100), (200,120), (140,200), filled left to right:

| Reg | Trapezoid 1 | Trapezoid 2 |
|-----|-------------|-------------|
| 0x124 / 0x128 / 0x12C | 0xFFFFFE20 / 0x280 / 0xFFFFF9C0 | (not rewritten) |
| 0x130 | 0xE823 | 0xC823 |
| 0x134 | 0x00640064 | |
| 0x138 / 0x13C / 0x140 | 0x280 / 0x640 / 0xFFFFFEC0 | 0xFFFFFF61 / 0x3C0 / 0xFFFFFB00 |
| 0x120 | 0x80648014 (trail X 100, 20 rows) | 0x80C88050 (trail X 200, 80 rows) |

On the 3D RAGE the first trapezoid has TRAIL_BRES_ERR = 0 and trail X = 102 instead,
which is the pre-step above.

### Colour, Z and alpha iterators

Each attribute is three registers: **X increment, Y increment, start**.

| Offset | Names [N] | Attribute | Format |
|--------|-----------|-----------|--------|
| 0x3C0–0x3C8 | RED_X_INC, RED_Y_INC, RED_START | red | signed 16.16, 0–255 scale |
| 0x3CC–0x3D4 | GREEN_… | green | 16.16 |
| 0x3D8–0x3E0 | BLUE_… | blue | 16.16 |
| 0x3E4–0x3EC | Z_X_INC, Z_Y_INC, Z_START | Z | Z-buffer units × 4096 (12 fractional bits) |
| 0x3F0–0x3F8 | ALPHA_X_INC, ALPHA_Y_INC, ALPHA_START | alpha, or the fog factor | 16.16 |

- **Start** is the attribute's plane evaluated at the **centre of the start pixel**,
  (X + 0.5, Y + 0.5) with X and Y from DST_Y_X. This held for all 300 triangles on
  both the RAGE II and the 3D RAGE (where X is the pre-stepped one).
- **X increment is in the fill direction**: for a right-to-left triangle it's the
  negative of ∂/∂x.
- Example (red/green/blue vertices as above): red = 0xFFFDC859, 0xFFFE5643,
  0x00FD0F4E (−2.217/px, −1.663/row, start 253.06 at (100.5, 100.5)).
- Z example, z = 0, 32768, 65535: Z_X_INC 0x000D5B4E = 213.71·4096, start
  0x00187C97 = 391.79·4096.
- The colour group is written only for smooth shading; **flat** shading writes the
  starts with zero increments, using the **last** vertex's colour; **solid** writes
  the solid colour as the starts.
- **Fog** sets SCALE_3D_CNTL to 0x022C12CF (fog mode 2, source factor 4 = As,
  destination 5 = 1−As) and puts the fog colour in DP_FRGD_CLR (0x2C4) as
  **0x00RRGGBB even on a 16 bpp surface**. The alpha group carries the vertex alpha
  as the fog factor.

### Texture iterators: quadratic

The 12 registers at 0x340–0x36C are two groups of six, S then T:

| Offset | Name [N] | Meaning |
|--------|----------|---------|
| 0x340 | S_X_INC2 | ∂²S/∂x² (second difference per pixel) |
| 0x344 | S_Y_INC2 | ∂²S/∂y² |
| 0x348 | S_XY_INC2 | ∂²S/∂x∂y (negated for right-to-left fill) |
| 0x34C | S_XINC_START | first X difference at the start pixel: `S(X±1) − S(X)` in the fill direction |
| 0x350 | S_Y_INC | first Y difference at the start pixel: `S(Y+1) − S(Y)` |
| 0x354 | S_START | S at the start pixel's centre |
| 0x358–0x36C | T_… | the same six for T |

So the RAGE II approximates perspective with a **quadratic** per triangle: stepping a
pixel adds XINC to S and X_INC2 to XINC; stepping a row adds Y_INC to S, Y_INC2 to
Y_INC and XY_INC2 to the row's XINC **[I]** (that is what forward differences of a
quadratic need; how the engine handles the lead edge's sideways steps isn't shown by
the driver).

The driver's quadratic is **exact at the three vertices and the three edge
midpoints**. At those six points it takes the perspective-correct coordinate
u = s̄ / w̄, where s̄ and w̄ are the CIF vertex s and w (u/w and 1/w in eye terms)
interpolated linearly, and solves for the six coefficients. For a test triangle with W = 1, 1, 1.02 all twelve
registers match this fit to the last bit or so, for both fill directions.

**Units**: signed fixed point where **1.0 (a whole texture) = 2²⁶** along the larger
map dimension. So a texel step is 2^(26 − Lmax), Lmax = log2 of the larger side
(TEX_SIZE_PITCH bits 7:4). Examples: 64×64 map, s 0→1 over 100 px gives
S_XINC_START 0x000B2164 (0.6957 texels × 2²⁰); 256×128 map, t 0→4 gives
T_Y_INC 0x001642C8 = 5.565 texels × 2¹⁸.

**Affine cases**: perspective level 0, or all three W equal, writes zero second-order
terms, and the first-order terms come from per-vertex s/w, t/w. Driver subdivision is
in [Perspective correction](#perspective-correction).

### Other RAGE II values

- SCALE_3D_CNTL: 0x020002CF untextured, 0x0300028F textured with a single-level map,
  0x0600028F mipmapped with filter 4. See the SCALE_3D_CNTL table for bit 24 and
  the filter modes.
- TEX_SIZE_PITCH: 0x666 for 64×64, 0x788 for 256×128.
- **TEX_n_OFF numbering runs backwards**: mip level k goes to TEX_(Lmax − k). A
  256×128 map with 9 levels writes the base to TEX_8_OFF (0x1E0) and the 1×1 level to
  TEX_0_OFF (0x1C0); a single-level 64×64 map writes only TEX_6_OFF (0x1D8). The
  hardware probably picks the slot from the LOD as a log2 size **[I]**.
- DP_PIX_WIDTH bits 31:28 = texel format (4 for RGB565, 3 for ARGB1555), as on the
  Rage Pro.
- **CLR_CMP_MSK** (0x304) is written at texture bind time with the bits that survive
  expanding the texel format to 8:8:8: 0x00F8FCF8 for RGB565, 0x00F8F8F8 for
  ARGB1555. Together with the ARGB8888 key, the RAGE II compares the chroma key
  after expansion to 8:8:8 **[I]**.
- Z_OFF_PITCH 0x14040000 for a 640-pixel-pitch Z buffer at 0x200000; Z_CNTL ends at
  0x111 for test on, write on, compare 1.

### 3D RAGE (class 0x100) differences

Same registers and values, except: SCALE_3D_CNTL default 0x020000CF (bit 9 clear),
and both edges are **pre-stepped in software** (above), so DST_Y_X, DST_BRES_ERR,
TRAIL_BRES_ERR and the trail start X can differ, with the iterator starts moved to
the new start pixel.

## Still open

1. The RAGE II engine's own stepping: the per-row edge update, how the iterators
   follow the lead edge's X steps, and whether the quadratic texture terms are
   stepped exactly as forward differences. The driver can't show these; a real card
   or ATI's GT-B register guide can. Also the RAGE II meaning of SCALE_3D_CNTL bit 9.
2. Rage Pro points, lines and screen rects (block 1 + 0x254, computed burst headers),
   and whether a per-vertex register window exists.
3. Names for the unnamed bits: TEX_CNTL 11/12/19/20/28/29/30, Z_CNTL 1,
   SCALE_3D_CNTL 1/3/5/8/29, ALPHA_TST_CNTL 12, CLR_CMP_CNTL 25, and block 0 + 0x378.
4. The bus-master start registers, which live in the display driver
   (`MACXW4.DRV` / `MACXW4.VXD`).
5. The DAC_CNTL bits used for texture palette loads (bits 8 and 11, plus the byte
   written to bits 31:24).
6. Arithmetic details for byte-exact output: blend and modulate rounding, dither
   matrix, and where inside a pixel the engine samples (the driver rounds X/Y to quarter
   pixels and adds one quarter on the RAGE II path).

The Rage Pro Direct3D HAL (`WIN9X\ATID3DR3.DL_`), the Rage II one (`ATID3D.DL_`) and
the NT OpenGL MCDs (`WINNT\ATIMCD.DLL`, `ATIMCDR3.DLL`) are in the same release and use
the same chip. They are the obvious cross-checks, and the MCD may have the
line/point paths in a clearer form.
