# macrun suite results: Mac OS 9 "ATI 3D Accelerator" 5.0.4

What the RAVE engine in the Mac OS 9 "ATI 3D Accelerator" extension (v5.0.4, 2001-03-07) writes to
the mach64 3D registers, as recorded by the macrun suite (the real extension running in macrun's PowerPC
interpreter against a fake mach64). The results are for MAME's atirage device and for the real-hardware
harness. Version 8.1, 2026-12-07; history in the changelog at the end.

Input: groups `init, geom, prims, tags, combos, tex` (about 10,860 cases) and `glblend, fog, multitex, chroma,
state2, mipsweep, snap, texcomp` (1,204 cases). All ran `ok` apart from 49 tex cases the engine refused and
40 multitex cases that call a method the engine doesn't provide (§6). Also run: `fog2, fogorder, ptrprobe,
fog3, multitex2` (760 cases; 8 ptrprobe cases fault on tags that expect a non-texture pointer, §6).

Tags: **[M]** seen in the emulated run · **[S]** checked against the suite's own inputs ·
**[W]** agrees with the Windows ATI3DCIF notes · **[D]** name/value confirmed from a published header
(NetBSD's copy of the DRM `mach64_drv.h`, or Xorg's `atiregs.h`) · **[N?]** name from the Mesa/DRM mach64 headers as I
remember them, *not* checked against a source · **[?]** unconfirmed reading · **[model]** limited by macrun.

Chip families: **3D RAGE** = code 0x102 (4754 r00). **RAGE II family** = 0x201–0x303 (RAGE II, II+DVD, IIC,
LT; the suite uses 0x205, 0x206, 0x303). **Pro family** = 0x304–0x415 (LT Pro, Rage Pro, XL; the suite uses
0x304, 0x406, 0x415). Within a family every tag had identical effects on every chip tested [M].

## 1. How the driver drives the chip

* **Deferral [M].** The driver queues a triangle and draws it at the next `Flush`/`RenderEnd` when it
  has any vertex alpha < 1 (blending), has an ARGB4444 texture, or when Blend = 2 (OpenGL) is in effect.
  The queue is drawn back to front by max vertex z (236/238 in geom). Contexts without Z (DrawPrivateNew
  flags bit 0) and FogMode 1 draw everything immediately.
* **Opaque and deferred draws differ in state.** Deferred triangles get alpha blending on (field 1), Z write
  off, and on the Pro software fog. Opaque draws carry the blend factors in SCALE_3D_CNTL too, with the
  alpha/fog field 0.
* All chip access is direct MMIO: no command buffers. FIFO room is polled through GUI_STAT only (free count in
  bits 25:16, busy in bit 0), so MAME must report free entries or the driver hangs. The Pro's vertex bursts and
  all texture uploads go through a cacheable alias of block 0 (`ATIMM_Reserved7`), written as `dcbz`/stores/`dcbst`.
* `ret` of void RAVE calls is leftover r3. GetInt/GetFloat returns are real (§6).
* The engine never reads CONFIG_CHIP_ID (0x0E0). The chip is identified only through the
  `ATIMM_GetVRAMInfo` code, an exact match on PCI revision << 24 | device. 0x4755 is not supported, and RAGE IIC
  needs revision 0x3A.
* **CPU stores to VRAM [M].** Besides the Pro palette (§9), the driver writes a few bytes at VRAM offsets
  4–15 in TtRegister, DrawPrivateNew, TextureNew, RenderStart and RenderEnd. TtRegister writes a word
  0x01010101 at offset 12, RenderStart writes 3 and another value at offsets 4–11, and RenderEnd clears offset 4.
  In the model, offset 0 is the start of VRAM (the base from `GetVRAMInfo` field 0), which on a real card is
  frame-buffer memory. Either the driver keeps a small scratch block there, or field 0 means something else [?].
* `CachedMMIO` line fills show up as reads of HOST_DATA0–7 and 0x6E0–0x6FC [model]. On a real PowerPC, a store
  miss to the cacheable alias without `dcbz` would read those registers too. Keep that in mind when the harness
  replays these streams.

## 2. Vertex snapping and RAGE II family edge setup [M][W]

* Vertices are float32, snapped to quarter pixels with **round-half-to-even** on every chip:
  `xq = round(4x) + 1` on the trapezoid chips and `round(4x)` (no bias) in the Pro burst. Checked on exact
  ties with even, odd and negative k: 956–960 edges per trapezoid chip and 240/240 triangles per Pro chip
  match. Every other tie rule fails [M][S]. This is the PowerPC `fctiw` default rounding.
* Edge registers match the Windows formula on all chips: INC = 4|dx|, DEC = −4dy, and ERR as in
  rage-pro-3d-registers.md. 3D RAGE then pre-steps in software (`while err > 0: err += dec`). The RAGE II
  hardware must do that pre-step itself.
* DST_Y_X (0x134): X in bits 30:16, Y in bits 14:0, each 15-bit signed. Triangles with zero area after snapping
  are skipped. The driver does no clipping; the scissor does it.

## 3. RAGE II family iterators [M]

* The iterator X sign follows **DST_CNTL bit 0** (7,625/7,626 triangles); bit 14 is irrelevant. This
  corrects the Windows label "bit 14 fill L→R / X inc in fill direction".
* X_INC = d·dc/dx (d = ±1 from bit 0), Y_INC = dc/dy. START = the plane evaluated at the start pixel centre
  (x + 0.5, y + 0.5 in pixels; X + 0.75, Y + 0.75 when measured in the edge walker's snapped coordinates, which carry
  the +¼ pixel bias), computed from the snapped vertices.
* Colour and alpha are 16.16 on 0–255. Z = z·0xFFFE000 (16-bit depth with 12 fraction bits).
* The driver skips iterators it doesn't need:

  | Condition                   | Iterators not written     |
  |-----------------------------|---------------------------|
  | ZFunction 0 (Z off)         | Z_X_INC, Z_Y_INC, Z_START |
  | opaque draw (alpha field 0) | ALPHA_*                   |
  | textured, TextureOp replace | RED/GREEN/BLUE_*          |

  TextureOp modulate loads the kd colour iterators. Alpha decal and Highlight write them as 0.
  ATI tag 1052 ≠ 0 flattens the colour iterators (X/Y increments 0) on the RAGE II family only [?].
* S/T are quadratic: an exact fit through 3 vertices + 3 edge midpoints with the vertices snapped. A triangle
  is subdivided when max/min invW > ~1.2 (1.19 no, 1.21 yes) at every texture size. The Pro never subdivides.

## 4. Pro family setup-engine burst [M]

Burst into the cacheable alias, kicked by ONE_OVER_AREA_UC (0x700). SETUP_CNTL (0x704) = 4 before each triangle.

| Offset      | Content (per vertex v1, v2, v3)                                               |
|-------------|-------------------------------------------------------------------------------|
| 0x6A0–0x6A8 | multitexture only: v3 secondary S, T, W                                       |
| 0x6AC/B8/C4 | S, T, W floats, vertex-major (u/w, v/w, 1/w)                                  |
| 0x6D0–0x6D8 | SPEC_ARGB: A = fog factor (255 = no fog), RGB = specular (§8)                 |
| 0x6DC–0x6E4 | Z = trunc(float32 z · 0xFFFE0000)                                             |
| 0x6E8–0x6F0 | ARGB = round(c · 255) per channel                                             |
| 0x6F4–0x6FC | X_Y in quarter pixels, round-half-even(4x), no bias; X in bits 31:16          |
| 0x700       | +1/(2A), 2A = (x1−x0)(y2−y0) − (x2−x0)(y1−y0) from the snapped values, y down |
| 0x728–0x73C | multitexture only, uncached writes: v1 and v2 secondary S, T, W               |

The DRM header names 0x728 (its 0x328; it numbers the blocks the other way round) `VERTEX_1_SECONDARY_S` [D].
The v3 secondary set at 0x6A0 is my inference from the data [M].

**With multitexture on (tag 33), the engine takes the second texture's coordinates from each vertex's ks
(specular) floats.** In the suite, v1 ks (0.1, 0.2, 0.3) → 0x728–0x730, v2 (0, 0, 0) → 0x734–0x73C,
v3 (0.5, 0.5, 0.5) → 0x6A0–0x6A8 [S]. The values are copied as given; which of them means S, T or W is
untested. Gouraud bursts start at 0x6C0 (S/T are skipped and W is 0).

**The second texture is bound with SetPtr 1018 [M].** On the Pro:

* SECONDARY_TEX_OFF (0x378) = the texture's VRAM offset. Only one offset is written: a mipmapped second
  texture is used at its top level only.
* TEX_SIZE_PITCH bits 27:16 = its log2 w | log2 max | log2 h, like the primary in 11:0. Primary 64×64 with
  secondary 32×32 gives 0x05550666, 128×16 gives 0x04770666, 256×256 gives 0x08880666.
* DP_PIX_WIDTH bits 7:4 = its texel format: 3 = 1555 (also the default), F = 4444, 6 = 8888 (RGB24), 2 = CI8.
  Xorg's `atiregs.h` names this field COMPOSITE_PIX_WIDTH (GTPro) [D].
* There are no separate filter, wrap or light-function settings for it: tags 35–40 change only the shared state
  (§6), with tag 34 at 0 or 1. How the two textures combine comes from TEX_CNTL: bit 8 (on), bits 9/10 (ATI tag
  1013) and bits 7:4 (float 51).

GetPtr 1018 reads the texture back. Turning tag 33 off again drops the multitexture bits but leaves
SECONDARY_TEX_OFF and TEX_SIZE_PITCH 27:16 set. On RAGE IIC the pointer is stored but changes no register.

## 5. State registers [M]

### Z_CNTL (0x14C), all chips except 3D RAGE (which never enables Z)

Bit 0 = test enable. Bits 6:4 = function: 0 never, 1 LESS, 2 LEQUAL, 3 EQUAL, 4 GEQUAL, 5 GREATER, 6 NOTEQUAL,
7 ALWAYS. Bit 8 = Z write (off for deferred triangles). RAVE ZFunction maps as 0→0x70 (off), 1→1, 2→3, 3→2, 4→5,
5→6, 6→4, 7→7. Values 8 and −1 leave the test on with function 0, and 15 and 16 give function 4 (table overrun).
PerspectiveZ, Antialias and BufferComposite have no effect. ATI tag 1066 renders into the Z buffer (DST = Z offset,
Z_CNTL = 0x10).

### SCALE_3D_CNTL (0x1FC)

| Bits  | Observed meaning                                                                          | Mesa name, as remembered [N?]          |
|-------|-------------------------------------------------------------------------------------------|----------------------------------------|
| 0     | always set                                                                                | PIX_EXPAND_DYNAMIC_RANGE               |
| 1     | dither mode: ATI tag 1040 = 2 sets bits 1+2; at 32 bpp bits 1:0 = 3 and 1040 is ignored   | DITHER_2D_TABLE (else error diffusion) |
| 2     | dither enable at 16 bpp (tag 1040 = 0 clears it); off at 32 bpp                           | DITHER_EN                              |
| 5     | 3D RAGE only; cleared when bilinear is on                                                 | TEX_CACHE_DIS                          |
| 7:6   | 1 = scaler pass (Pro palette load), 2 = texture, 3 = shade                                | SCALE_3D_FCN                           |
| 9     | always on 0x2xx/0x30x; Pro only with multitexture                                         | TEX_CACHE_SPLIT                        |
| 10    | ATI tag 1039                                                                              | (APPLE_YUV_MODE? doubtful)             |
| 12:11 | **one field**: 0 off, 1 alpha blend, 2 fog; 3 never seen                                  | ALPHA_FOG_EN                           |
| 18:16 | blend src (§7)                                                                            | ALPHA_BLEND_SRC                        |
| 21:19 | blend dst (§7)                                                                            | ALPHA_BLEND_DST                        |
| 23:22 | 0 replace, 1 modulate, 2 alpha decal                                                      | TEX_LIGHT_FCN                          |
| 24    | mipmapping off                                                                            | MIP_MAP_DISABLE                        |
| 25    | bilinear magnify                                                                          | BILINEAR_TEX_EN                        |
| 27:26 | 2 = linear minify; 3 = GL_LINEAR_MIPMAP_LINEAR on RAGE II; 26 alone with Pro multitexture | TEX_BLEND_FCN (3 = TRILINEAR)          |
| 28    | set for pixtypes 0 and 2 (1555), and on every chip when alpha test is on (1024 + 31 + 46) | TEX_AMASK_AEN                          |
| 30    | texel alpha (pixtypes 0, 2, 10)                                                           | TEX_MAP_AEN                            |

Bits 12:11 are never both set in about 380,000 kicks. That's why the Pro fogs blended triangles in software
(§8). The Mesa names in this table and the next ones are a recollection, so treat them as hints until checked.
Only the DATATYPE values in §9 are confirmed [D].

### ALPHA_TST_CNTL (0x150), Pro family only

| Bits  | Observed meaning                                                                                        |
|-------|---------------------------------------------------------------------------------------------------------|
| 0     | alpha test enable: ATI tag 1024 ≠ 0                                                                     |
| 6:4   | test function from tag 31, same remap as Z (1→1, 2→3, 3→2, 4→5, 5→6, 6→4); 0 and 7 give 7; default 7    |
| 10    | always set (default word 0x470)                                                                         |
| 12    | **alpha source**: 1 for untextured draws and DrawBitmap, 0 for textured triangles                       |
| 23:16 | alpha reference = trunc(ref · 256) clamped to 255, from float tag 46 (0.3→0x4C, 0.75→0xC0, ≥1→0xFF) [S] |
| 31    | specular add: Highlight, and the Pro software fog                                                       |

### TEX_CNTL (0x374), Pro family only; default 0x40880070

| Bits  | Set by                                                            | Mesa name, as remembered [N?]     |
|-------|-------------------------------------------------------------------|-----------------------------------|
| 3:0   | ATI tag 1010 (int, clamped to 15) or float tag 41 · 15, truncated | LOD bias                          |
| 7:4   | float tag 51 · 15, truncated (default 7)                          | composite factor                  |
| 8     | multitexture (tag 33)                                             | TEXTURE_COMPOSITE                 |
| 9/10  | ATI tag 1013: value 2 → bit 10, any other non-zero → bit 9        | composite combine?                |
| 11    | ATI tag 1015 (RenderEnd also sets bit 12)                         |                                   |
| 12    | ATI tag 1016                                                      |                                   |
| 13    | ATI tag 1019                                                      |                                   |
| 17/18 | clamp U/V: GL tags 101/102 (value 1 or GL_CLAMP) and tags 37/38   | TEXTURE_CLAMP_S/T                 |
| 19    | always set                                                        | TEX_ST_DIRECT?                    |
| 22:21 | ATI tag 1017, odd values                                          | VQ compression (tex / composite)? |
| 23    | set when a texture is (re)bound, clear on repeat draws            | TEX_CACHE_FLUSH                   |
| 26/27 | ATI tag 1030 → 26; 1031 → 26 or 27 depending on the draw          |                                   |
| 30    | cleared for CLUT textures                                         | TEX_CACHE_SIZE?                   |
| 31    | multitexture (tag 33)                                             | SECONDARY_STW                     |

SECONDARY_TEX_OFF (0x378) stays 0 unless a second texture is bound with SetPtr 1018 (§4).

### Colour compare (chroma key) [M][S]

Chroma keying is driven by ColorTableNew's third argument, which acts as a **flag meaning "index 0 is
transparent"**, not as an index. A transparent value of 5 keyed out entry 0, not entry 5:

| Chips            | CLR_CMP_CLR (0x300)                     | CLR_CMP_MSK (0x304) | CLR_CMP_CNTL (0x308)            |
|------------------|-----------------------------------------|---------------------|---------------------------------|
| 3D RAGE, RAGE II | entry 0's RGB (0x40B70EEE in the suite) | 0x00FFFFFF          | 0x02000005: texel source, EQUAL |
| Pro family       | 0 (the index)                           | 0x000000FF          | 0x02000005                      |

The RAGE II family compares the expanded colour; the Pro compares the raw 8-bit index. Untextured draws in the
same frame get 0x02000000 (function FALSE: nothing is discarded). Xorg's `atiregs.h` confirms the fields:
CLR_CMP_FN 2:0 (0 FALSE, 1 TRUE, 4 NOT_EQUAL, 5 EQUAL) and CLR_CMP_SRC 25:24 (2 = texel) [D]. Without the flag,
CLR_CMP_CNTL = 0. Tag 30 has no effect in any combination.

### Other registers

* **DP_WRITE_MASK (0x2C8)** ← ChannelMask (tag 27) in 1555 bits: 1 R = 0x7C00, 2 G = 0x03E0, 4 B = 0x001F,
  8 A = 0x8000, OR-ed (e.g. 7 = 0x7FFF). Value 16 gives 0. ATI tags 1034/1036/1037 = 0 mask A/G/B singly.
* **DP_FRGD_CLR (0x2C4)** has three uses [M][S]:

  | Use                       | Source                                    | Format                                                                                     |
  |---------------------------|-------------------------------------------|--------------------------------------------------------------------------------------------|
  | Z clear (RenderStart 1st) | float tag 112, default 1                  | trunc(z · 65535), replicated; 16-bit at 32 bpp too (0.25 → 0x3FFF3FFF)                     |
  | colour clear, 16 bpp      | float tags 1–4 = A, R, G, B; default 0    | 1555 replicated; channel = trunc(c · 255) >> 3 (0.7 → 22); A bit set if trunc(a · 255) ≠ 0 |
  | colour clear, 32 bpp      | same                                      | ARGB8888, trunc(c · 255) (0.25 → 0x3F, 0.75 → 0xBF)                                        |
  | fog colour (draws)        | ATI floats 1003 R, 1004 G, 1005 B, 1006 A | ARGB8888, round-half-even of float32 c·255, clamped (0.3 → 0x4C, 0.9 → 0xE6)               |

  The Windows notes called the fog colour "0x00RRGGBB"; on the Mac it carries alpha in bits 31:24.
* **Scissor** tags 105–108 go straight into SC_LEFT_RIGHT/SC_TOP_BOTTOM. Max values are stored as value − 1,
  masked (0 → 0x1FFF / 0x7FFF).
* **GL DrawBuffer (tag 100)**: values 1, 2, 3, 5, 6, 7, 15 and −1 switch to the front buffer; 0, 4, 8 and 16 do
  nothing. The window offset shows up as garbage (SC_TOP_BOTTOM 0x1B751996) [model: GDevice/port fields not set up].
* ATI tag 1020 skips the RenderStart clears; tags 1043 and 32 skip the RenderEnd blit.
* At 32 bpp DP_PIX_WIDTH is 0x00060606 (2D) and 0x300302x6 (3D). DP_PIX_WIDTH bits 7:4 hold the second
  texture's format on the Pro (§4).

## 6. RAVE tag map [M]

GetInt/GetFloat read back the value set unless noted (booleans read back as 1, enums are clamped). Engine tag
numbers beyond the RAVE ones below are ATI-specific.

| Tag        | Probably (RAVE 1.6) [?]                    | Effect                                                                                                                                                                |
|------------|--------------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| 0          | ZFunction                                  | Z_CNTL (§5)                                                                                                                                                           |
| 9          | Blend                                      | 0 src ONE; 1 src SRCALPHA; 2 OpenGL (§7); ≥3 src SRCALPHA for deferred only (quirk)                                                                                   |
| 11         | TextureFilter                              | 1, 2 → S3D bits 25+27 (3D RAGE also clears bit 5)                                                                                                                     |
| 12         | TextureOp                                  | modulate bit → modulate; 4, 6 → alpha decal; Highlight (2) on Pro → specular add + SPEC = ks                                                                          |
| 17         | FogMode                                    | 1 alpha, 2 linear, 3 exp, 4 exp²; values > 4 read back as 4; ignored once any float 1003–1009 is set (§8)                                                             |
| 27         | ChannelMask                                | DP_WRITE_MASK                                                                                                                                                         |
| 28–30      | ZBufferMask, ZSortedHint, ChromakeyEnable? | no register effect on any chip, alone or with any float tag                                                                                                           |
| 31         | AlphaTestFunc                              | Pro: ALPHA_TST_CNTL 6:4 (enable comes from ATI tag 1024); values > 6 read back as 7                                                                                   |
| 32         | DontSwap                                   | no RenderEnd blit (reads back as 1)                                                                                                                                   |
| 33         | MultiTextureEnable                         | Pro: TEX_CNTL 8+31, S3D 26+9, secondary S/T/W from ks (§4); older chips: nothing                                                                                      |
| ptr 13, 26 | Texture                                    | SetPtr binds the primary texture (GetPtr 26 reads back 0)                                                                                                             |
| ptr 1018   | (ATI second texture)                       | Pro: SECONDARY_TEX_OFF and TEX_SIZE_PITCH 27:16 (§4); older chips: stored, no effect                                                                                  |
| 34         | MultiTextureCurrent                        | no effect: 35–40, SetPtr 13 and SetPtr 1018 act the same with 34 = 1                                                                                                  |
| 35         | MultiTextureOp                             | **primary** light function: 4 → alpha decal, other non-zero → modulate (6 → modulate, unlike tag 12)                                                                  |
| 36         | MultiTextureFilter                         | same as TextureFilter, on the primary texture                                                                                                                         |
| 37/38      | MultiTextureWrapU/V                        | Pro: TEX_CNTL 17/18                                                                                                                                                   |
| 39/40      | MultiTextureMag/MinFilter                  | same as GL tags 103/104                                                                                                                                               |
| 101/102    | GL TextureWrapU/V                          | Pro: TEX_CNTL 17/18 for value 1 or GL_CLAMP (0x2900); GL_REPEAT and GL_CLAMP_TO_EDGE: no clamp                                                                        |
| 103        | GL MagFilter                               | value 1: bit 25. With a mipmapped texture and TextureFilter 2, GL enums change nothing                                                                                |
| 104        | GL MinFilter                               | value 1: bits 25+27 (3D RAGE/RAGE II), bit 27 (Pro); GL_LINEAR_MIPMAP_LINEAR → bit 26 too on RAGE II                                                                  |
| 109/110    | GL BlendSrc/BlendDst                       | only with Blend = 2 (§7)                                                                                                                                              |
| 1002       | (ATI fog mode)                             | the engine's own fog mode: 1 exp, 2 exp², 3 alpha, 4 linear (= FogMode 3, 4, 1, 2); reads back ≤ 4; works after fog floats; GetInt 17 then reads the translated value |
| 1039       | (ATI)                                      | S3D bit 10                                                                                                                                                            |
| 1040       | (ATI dither)                               | 0 off, 1 default, 2 2D-table dither; ignored at 32 bpp                                                                                                                |

* **Second texture**: SetPtr 13 always binds the primary texture, even with tag 34 = 1. The second texture is
  bound with **SetPtr 1018** (found by probing SetPtr/GetPtr on tags 0–60 and 1000–1070). SetPtr 1028, 1029, 1033
  and 1063 fault when given a texture pointer: they expect other structures, and 1063 is called through as code,
  so it's probably a callback.
* **SubmitMultiTextureParams is not provided by this engine**: its draw-method slot is 0, so every call faulted
  (40/40) [M].

## 7. Blending [M]

| Blend value   | Immediate opaque draws             | Deferred draws (alpha field 1)                  |
|---------------|------------------------------------|-------------------------------------------------|
| 0 PreMultiply | src ONE, dst INVSRCALPHA (field 0) | src ONE, dst INVSRCALPHA                        |
| 1 Interpolate | src SRCALPHA, dst INVSRCALPHA      | src SRCALPHA, dst INVSRCALPHA                   |
| 2 OpenGL      | none (all deferred)                | factors from GL BlendSrc/BlendDst (table below) |
| ≥ 3           | like 0                             | like 1                                          |

**GL factors (Blend = 2) [M][S]**, as SCALE_3D_CNTL field values (src 18:16, dst 21:19). The codes match
the Mesa/Xorg names ZERO 0, ONE 1, DST_COLOR / SRC_COLOR 2, INV 3, SRCALPHA 4, INVSRCALPHA 5, DSTALPHA 6,
INVDSTALPHA 7 (Xorg's `MACH64_ALPHA_BLEND_*` names appear in its render code; the numeric values are inferred
from this data):

| GL enum                | src: 3D RAGE/RAGE II | src: Pro | dst: 3D RAGE/RAGE II | dst: Pro |
|------------------------|----------------------|----------|----------------------|----------|
| GL_ZERO                | 0                    | 0        | 0                    | 0        |
| GL_ONE                 | 1                    | 1        | 1                    | 1        |
| GL_SRC_COLOR           | 1 (invalid)          | 1        | 2                    | 2        |
| GL_ONE_MINUS_SRC_COLOR | 1 (invalid)          | 1        | 3                    | 3        |
| GL_SRC_ALPHA           | 4                    | 4        | 4                    | 4        |
| GL_ONE_MINUS_SRC_ALPHA | 5                    | 5        | 5                    | 5        |
| GL_DST_ALPHA           | 1 (= ONE)            | 6        | 1 (= ONE)            | 6        |
| GL_ONE_MINUS_DST_ALPHA | 0 (= ZERO)           | 7        | 0 (= ZERO)           | 7        |
| GL_DST_COLOR           | 2                    | 2        | 1 (invalid)          | 1        |
| GL_ONE_MINUS_DST_COLOR | 3                    | 3        | 1 (invalid)          | 1        |
| GL_SRC_ALPHA_SATURATE  | 1                    | 1        | 1                    | 1        |

Factors that are invalid for that side fall back to ONE. The older chips have no destination alpha, so DST_ALPHA
is treated as 1. When the pair reduces to (ONE, ZERO), the driver turns blending off (alpha field 0): 10 pairs on
the older chips and 4 on the Pro. With Blend = 2 every triangle is deferred.

Deferred triangles load the alpha iterator with vertex alpha (RAGE II family: 16.16, 127.45/127.5 for α = 0.5).

## 8. Fog [M]

**FogMode must be set before any fog float [M].** If any of the ATI floats 1003–1009 (fog colour, density,
probably start/end) is set before SetInt 17, the engine ignores FogMode: GetInt 17 reads back 0 and nothing is
fogged. That held for each of the seven floats alone and for both modes tested (1 and 3), on RAGE IIC and the Pro
(group `fogorder`, 84 cases). Floats set *after* FogMode work, and SetInt calls in either order make no
difference. Groups `fog` and `fog2` set the colour first, so all 280 of their cases ran without fog. After a fog
float, SetInt 17 stays ignored even when repeated, but the ATI fog mode **tag 1002 still works**: 1002 = 1, 2, 3, 4
selects exp, exp², alpha, linear, and GetInt 17 then reads 3, 4, 1, 2 (`fog3`). So tag 1002 is the engine's own mode,
and FogMode 17 is a RAVE front end that the fog floats lock out.

**Fog parameters [M][S]** (Pro, `fog3`; every case matches): float **1007 = density**, **1008 = start**,
**1009 = end**. Defaults are density 1, start 0, end 1. With w = 1/invW (eye depth):

* linear: F = 255 if w < start; else 0 if w ≥ end; else round(255·(end − w)/(end − start)). The w < start test
  comes first, so start > end gives 255 up to start and 0 beyond.
* exp: F = round(255·e^(−d·w/E)), d = density clamped to [0, 1] (0 = no fog, values above 1 act as 1), E = end if
  end > 1, else 1. Start has no effect.
* exp²: F = round(255·e^(−(d·w/E)²)) with the same d and E, **but the exponent wraps**. Once (d·w/E)² passes about
  8.03 the factor comes back up instead of going to 0: w = 3 → 97 and w = 7 → 114 at the defaults; d = 0.5,
  w = 7 → 4. That fits a table indexed modulo about 8.03. It's a driver bug, and on a real card it would show as
  distant exp² fog brightening again.

None of the parameters change anything on RAGE IIC: modes 2–4 always feed a constant 255.0 alpha there.

### RAGE II family and 3D RAGE

| FogMode | Opaque (immediate) draws                                                                                     | Blended (deferred) draws  |
|---------|--------------------------------------------------------------------------------------------------------------|---------------------------|
| 1 alpha | field 2, alpha iterator = vertex alpha; *everything* drawn immediately, so alpha means fog, not transparency | n/a                       |
| 2, 3, 4 | field 2, alpha iterator constant 255.0 (no visible fog)                                                      | field 1 blend, **no fog** |

The older chips' hardware fog arithmetic therefore can't be tested from the Mac side.

A recording of Nanosaur on a real RAGE II Mac shows no fog, as this predicts
(https://www.youtube.com/watch?v=XsqwlRAQ4OQ; noted 2026-12-21). Recordings of iMac G3s that do show fog are most
likely of later models: the slot-loading iMacs have a Rage 128, and the last tray-loading ones a Rage Pro.

### Pro family, hardware fog (opaque draws)

SPEC_ARGB alpha = fog factor F (255 = no fog), from eye depth w = 1/invW at the default parameters:

| Mode   | F                                                  | Observed (w = 1, 2, 4)                                  |
|--------|----------------------------------------------------|---------------------------------------------------------|
| alpha  | round(α · 255)                                     | 0x80 for α = 0.5                                        |
| linear | see the formula above; 0 at the defaults for w ≥ 1 | 0, 0, 0                                                 |
| exp    | round(255 · e^(−d·w/E))                            | 0x5E, 0x23, 0x05 (defaults); 0x9B, 0x5E, 0x23 (d = 0.5) |
| exp²   | round(255 · e^(−(d·w/E)²)), wraps past ~8.03       | 0x5E, 0x05, 0x00 (w = 3 → 97, w = 7 → 114)              |

The factor is rounded to nearest, not ceiled: e.g. 255·e^(−0.375) = 175.25 → 175 and 255·e^(−0.6) = 139.95 → 140 (`fog3`).

### Pro family, software fog (blended triangles, and alpha-decal textures)

The alpha/fog field can't be blend and fog at once, so for blended triangles the driver bakes fog into the
vertex colours and turns on specular add (ALPHA_TST_CNTL bit 31):

| Triangle           | Light fcn  | ARGB RGB        | SPEC RGB    |
|--------------------|------------|-----------------|-------------|
| Gouraud            | (shade)    | c·f + fog·(1−f) | 0           |
| textured, replace  | → modulate | f (grey)        | fog·(1−f)·α |
| textured, modulate | modulate   | kd·f            | fog·(1−f)·α |

Observed with α = 0.5, fog white:

| Case        | f            | ARGB RGB | SPEC |
|-------------|--------------|----------|------|
| exp, w = 1  | 0.368        | 0x5E     | 0x50 |
| exp, w = 2  | 0.135        | 0x23     | 0x6E |
| exp, w = 4  | 0.018        | 0x05     | 0x7D |
| exp², w = 4 | ~0           | 0x00     | 0x7F |
| linear      | 0 (or below) | 0x00     | 0x80 |

The modulate case gave 0x18 for kd = 0.25 at w = 1, i.e. round(64 · f), not round(0.25 · 255 · f). With a coloured
fog (0.3, 0.6, 0.9, from `fogorder`) the same structure holds per channel: Gouraud ARGB = c·f + fog_c·(1−f), textured
SPEC = fog_c·(1−f)·α. For example, at w = 1 SPEC = 0x183048 and the blue Gouraud vertex is 0x3060EF. Each channel is
within 1 of the exact value, but no single rounding rule fits all of them. All of this is
driver-side arithmetic, so it only changes which values MAME receives. Only the *meaning* of SPEC and specular
add matters for the emulation.

**Alpha decal + fog (opaque) is odd [?]:** field 2 (fog) stays on, SPEC alpha = 0, ARGB RGB = f, SPEC RGB =
(1−f)·fog, and specular add is off. If F = 0 means full fog colour in hardware, the software values would be
wasted. This is a good first probe for the real-hardware harness.

## 9. Textures [M][S]

* **Upload**: a 2D host-data blit into VRAM through HOST_DATA0–7 (all eight must feed host data), rows bottom-up
  (top-down with TextureNew flag 64). 16-bit texels raw, including RGB16's bit 15 (154/154 uploads of pixtypes
  1, 2 and 10 match the seeded images [S]). Alpha1 → 0xFFFF/0, CL4 → 8-bit high nibble first, CL8 raw,
  RGB24 → 0xFFRRGGBB (217/217 uploads match [S]).
* **Flag 32** (NoCopy?) allocates VRAM and uploads nothing.
* **Texel formats** in DP_PIX_WIDTH 31:28, with names confirmed by the DRM header [D]: 2 = CI8, 3 = ARGB1555,
  4 = RGB565, 6 = ARGB8888, 7 = RGB332, 8 = Y8, 9 = RGB8, 11/12 = VYUY/YVYU422, 14 = AYUV444, 15 = ARGB4444.
  The engine uses 2 (CL4/CL8 and the broken 32-bit types), 3, 6 and 15. DP_PIX_WIDTH low bits per family:
  0x303 (3D RAGE), 0x203 (RAGE II), 0x233 (Pro).
* **TEX_SIZE_PITCH (0x370)**: log2 w | log2 max(w,h) << 4 | log2 h << 8 (256×32 → 0x588). The level of size 2^k goes
  in TEX_k_OFF (0x1C0 + 4k), packed contiguously with no alignment.
* **Refused**: pixtypes 7, 9, 11, 12, 13 and non-power-of-two sizes.
* **32-bit pixtypes 3/4**: AllocVRAM size 0, then 8 KB uploaded as 8-bit host data and drawn as CI8 with blend
  ZERO / INV_SRC_COLOR. That looks broken, not like a real format. It doesn't change when the
  `GetTexCompressLevel` stub returns 0, 1, 2 or 3 (36/36 cases identical per type), so that return value is not
  what this path depends on [model].
* **Mipmaps**: the RAGE II family and 3D RAGE mipmap. **The Pro never mipmaps**: in 131 mipsweep cases (every ATI
  int tag at 0/1/2, GL filter/wrap enums, TextureNew flags 2|4, 2|8, 2|16, 2|64) it uploads every level but keeps
  SCALE_3D_CNTL bit 24 set and programs only the top TEX_k_OFF.
* **Palettes**:
  * RAGE II family: binding a CLUT texture (SetPtr) zeroes all 256 entries. The table is then loaded in
    RenderStart and again in every DrawTriTexture via TEX_PALETTE (0x37C) as `index << 24 | RGB`. RGB comes from
    the table's big-endian xRGB words (the top byte is dropped). CL8 tables load 256 entries, CL4 tables 16;
    all match the seeded table [S]. Around the loads the driver read-modify-writes DAC_CNTL (0x0C4) and
    CONFIG_STAT0 (0x0E4); the suite's fake chip reads both as 0 (CONFIG_STAT0 4), so its logs show 0xD00 and
    0x24/0x04. Rerun on `tex/9A004754/cl5_table0` with a RAGE II+DVD's values read back (DAC_CNTL
    0x8701200A, CONFIG_STAT0 0x15) [M, 2026-12-16]:
    * TtRegister: DAC_CNTL = (x | 0x100) & ~0x800, DAC_REGS byte 0 = 0, DAC_CNTL = x.
    * SetPtr: CONFIG_STAT0 |= 0x20; DAC_CNTL |= 0xD00; the 256 TEX_PALETTE writes; DAC_CNTL and CONFIG_STAT0
      put back.
    * RenderStart and DrawTriTexture: DAC_CNTL |= 0xD00, the palette again (under SCALE_3D_CNTL 0x12902C5),
      and the triangles drawn with DAC_CNTL bits 8, 10 and 11 still set.
    * RenderEnd: DAC_CNTL = x | 0x400 (bits 8 and 11 cleared, 10 left set).
    The streams for 0x205 (4754 rev 9Ah, plain RAGE II), 0x206 (IIC) and 0x303 (LT) are identical here
    (4,386 writes).
  * Pro family: no TEX_PALETTE writes. TtRegister clears 2048 bytes of VRAM at the palette area. RenderStart
    stores the table there with the CPU, then loads it with a scaler pass: SCALE_3D_CNTL = 0x40 (fcn 1),
    TEX_CNTL = 0x40800000, SCALE_OFF (0x1C0) = 0x296804 (CL8) or 0x296004 (CL4), SCALE_WIDTH (0x1DC) = 0x400,
    SCALE_HEIGHT (0x1E0) = 2, a 32×1 destination, and DP_WRITE_MASK = 0. **VRAM layout [M][S]**: the CL8 table
    lies at 0x296800, 8 bytes per slot. Slot i holds entry i and then entry i + 128, each as big-endian RGB565
    written twice (`e_i e_i e_i+128 e_i+128`). That's 256/256 entries, so the Pro palette is 16-bit RGB565.
    SCALE_OFF points 4 bytes into the block. The area's address follows the model's buffer layout (0x32C000 at
    32 bpp) [model].
  * 3D RAGE: CLUT textures upload as CI8 and draw with format 2, but **no palette is ever loaded** [M].

## 10. Primitives [M]

Points and lines use the 2D Bresenham engine (DST_BRES_LNTH kick, DST_CNTL octant bits 2:0) with SCALE_3D_CNTL in
shade mode on every chip, Pro included; line width is ignored. DrawVGouraud/DrawVTexture modes 0–2 use Bresenham,
modes 3–5 and TriMesh use triangles. DrawBitmap draws two textured triangles. RenderEnd does one back-to-front
blit with DP_SRC = 0x300 (foreground from the blit source), then restores DP_SRC to 0x503 (RAGE II family) or 0x505 (Pro family
and 3D RAGE). What the RAGE II cards draw for these lines: [rage2dvd-hardware.md](rage2dvd-hardware.md), "Lines and
points".

## 11. Chip-family differences at a glance

| Feature                         | 3D RAGE (0x102)         | RAGE II family         | Pro family                                      |
|---------------------------------|-------------------------|------------------------|-------------------------------------------------|
| Edge setup                      | trapezoid + SW pre-step | trapezoid, HW pre-step | setup-engine burst                              |
| Z buffer                        | never                   | yes                    | yes                                             |
| SCALE_3D_CNTL marker bit        | 5                       | 9                      | 9 only with multitexture                        |
| Fog linear/exp/exp²             | none                    | none                   | HW (opaque), SW (blended); start/end/density    |
| Alpha test, specular, U/V clamp | no                      | no                     | yes                                             |
| GL blend DST_ALPHA factors      | no (→ ONE/ZERO)         | no (→ ONE/ZERO)        | yes (6/7)                                       |
| Multitexture (tag 33)           | no                      | no                     | yes: SetPtr 1018, ks coords, shared filter/wrap |
| Texture palette                 | none loaded             | TEX_PALETTE, 24-bit    | RGB565 in VRAM + scaler pass                    |
| Chroma key compare              | expanded colour         | expanded colour        | 8-bit index                                     |
| Perspective textures            | subdivided (W > ~1.2)   | subdivided (W > ~1.2)  | per-vertex S/T/W                                |
| Mipmaps on Mac                  | yes                     | yes                    | uploaded, never enabled                         |

## 12. Open items

**Answered by the follow-up groups**: GL blend factors (`glblend`, §7), chroma key (`chroma`, §5), alpha test and
clear formats (`state2`, §5), Pro mipmaps (`mipsweep`, §9: never), snap tie rule (`snap`, §2), 32-bit textures
vs `GetTexCompressLevel` (`texcomp`, §9: no effect), the multitexture coordinate source (`multitex`, §4), why fog
stayed off (`fogorder`, §8), the second-texture SetPtr tag (`ptrprobe`, §6), fog parameters and tag 1002 (`fog3`,
§8), the second texture's registers (`multitex2`, §4). `fog` and `fog2` ran without fog (§8) and answered nothing.
No suite groups are pending.

**Still open:**

* Driver: the 32-bit pixtype path (it may depend on another ATIMM call); what VRAM offsets 4–15 are; the exact
  rounding of the Pro software fog (driver-side, only affects values MAME receives); the period of the exp² wrap.
* Model: realistic TtRegister-time reads (0x02C, 0x034, 0x07C, 0x0A0, 0x0C4, 0x0E4, which need real-card values),
  and the window position for GL DrawBuffer.
* Real hardware (harness): alpha decal + fog on the Pro; RAGE II per-row stepping and sideways edge steps;
  quadratic stepping exactness; dither, blend, filter and fog rounding; span direction and coverage; how the
  Pro scaler pass turns the RGB565 VRAM block into palette entries.

## 13. Analysis scripts (rage-mac-suite-scripts/)

* `m64.py`: loader, register names, state replay.
* `tagdiff2.py`: diffs every kick of every phase against a per-chip modal baseline, counting a missing register as
  its own value. Phases are matched by (op, n-th occurrence), so cases with different numbers of Set calls line
  up. `--group` prints one line per tag and distinct effect. Example:
  `python3 tagdiff2.py tags.jsonl.gz 206,406 "" --group --regs 1FC,150,374`.
* `progather.py`: matches every Pro burst vertex back to its RAVE input vertex, taking deferral into account.
  Used for the fog tables.
* `snapcheck.py`: tests tie-rounding rules against the snap group (edges on trapezoid chips, X_Y on the Pro).
* `edgecheck2.py`, `edgecheck_prestep.py`: trapezoid ERR/INC/DEC against the formula (RAGE II, 3D RAGE).
* `tagdiff.py`: the original first-kick-per-phase diff, superseded by `tagdiff2.py`.

## Changelog

* **v8.1, 2026-12-07 (repo tidy).** Corrected §10: RenderEnd's blit uses DP_SRC 0x300 and then restores 0x503/0x505.
  Stated the iterator start point in both coordinate systems (§3). The scripts now live in `rage-mac-suite-scripts/`.
* **v8, 2026-12-07 (groups fog3, multitex2).**
  - Added: fog parameters, with float 1007 density, 1008 start and 1009 end, and exact F formulas for linear,
    exp and exp².
  - Found: the exp² wrap bug.
  - Added: tag 1002 is the engine's fog mode and still works after fog floats; the parameters change nothing on
    RAGE IIC.
  - Added: the second texture's registers (SECONDARY_TEX_OFF, TEX_SIZE_PITCH 27:16, DP_PIX_WIDTH 7:4 =
    COMPOSITE_PIX_WIDTH); it has no separate filter/wrap/op state; tag 34 has no effect.
* **v7, 2026-12-07 (groups fogorder, fog2, ptrprobe).**
  - Found: FogMode is ignored when any float 1003–1009 was set before it (GetInt 17 reads 0). That explains the
    fog-less `fog` and `fog2` groups.
  - Added: float 1007 = exp density; coloured software fog follows the same formulas per channel.
  - Added: SetPtr 1018 binds the second texture (SECONDARY_TEX_OFF, TEX_SIZE_PITCH 27:16); SetPtr 26 binds the
    primary; tags 1028/1029/1033/1063 take non-texture pointers.
  - New suite groups fog3 and multitex2 (now in macrun.zip).
* **v6, 2026-12-07 (follow-up groups glblend, fog, multitex, chroma, state2, mipsweep, snap, texcomp).**
  - Added: the GL blend factor table; DST_ALPHA only on the Pro; (ONE, ZERO) turns blending off.
  - Added: chroma key comes from ColorTableNew's transparent flag (entry 0), with the compare registers; tag 30
    does nothing.
  - Added: multitexture coordinates come from the vertices' ks floats (v3 at 0x6A0); tag 34 does nothing;
    SetPtr 13 always binds the primary; SubmitMultiTextureParams is not provided.
  - Added: alpha reference = trunc(ref·256); func 0 → 7; S3D bit 28 with alpha test.
  - Added: clear formats at 16 and 32 bpp; Z clear stays 16-bit; dither ignored at 32 bpp; fog colour is
    round-half-even of float32 c·255.
  - Added: snap tie rule settled (round-half-even, all chips); the Pro never mipmaps; GL_LINEAR_MIPMAP_LINEAR
    → trilinear on RAGE II; only GL_CLAMP clamps.
  - Added: the Pro palette is RGB565 in VRAM (layout given); the CPU VRAM stores at offsets 4–15;
    `GetTexCompressLevel` has no effect.
  - Found: fog stayed off in `fog` (ordering caveat in §8).
  - New suite groups fog2, fogorder and ptrprobe (now in macrun.zip). New script snapcheck.py; tagdiff2.py matches phases by occurrence.
  - Corrected: alpha reference rounding (was round(ref·255)).
* **v5, 2026-12-07.** Merged every earlier version into one text; no findings changed. Added the follow-up suite
  groups and macrun's VRAM store logging.
* **v4, 2026-12-07 (tags, combos and tex reruns with the fixed suite).**
  - Added: SCALE_3D_CNTL bits 12:11 are one alpha/fog field. ALPHA_TST_CNTL bit 12 is the alpha source.
  - Added: tags 27–40 identified by effect; more Pro TEX_CNTL fields; three uses of DP_FRGD_CLR.
  - Added: Pro software fog formulas; RAGE II family has no fog for blended triangles; the alpha-decal + fog oddity.
  - Added: palettes verified (RAGE II TEX_PALETTE, Pro scaler pass, none on 3D RAGE); RGB16 bit 15 raw; flag 32.
  - Added: Blend ≥ 3 quirk; iterators the driver skips; per-family tag equivalence; DATATYPE names from the DRM header.
  - Corrected: tag 33 is multitexture, not chroma key. ALPHA_TST_CNTL bit 12 is not "blended triangles".
* **v2–v3, 2026-12-07 (geom rerun with the fixed suite).**
  - Added: RAGE II-family geometry settled on ~2,700 random triangles per chip: snapping, edge formula,
    3D RAGE software pre-step, iterator X sign from DST_CNTL bit 0, iterator START at the start-pixel centre,
    Z scale, DST_Y_X field widths, subdivision threshold.
  - Added: Pro burst layout settled (XY without bias, ONE_OVER_AREA sign convention, Z truncation).
  - Added: deferred triangles drawn back to front by max z.
  - Added: texture upload formats checked against the seeded inputs (217/217).
  - Fixed the suite: opaque triangle in draw_block, geom ending with RenderEnd, distinct colour-table bytes,
    CONFIG_CHIP_ID following the chip code.
* **v1, 2026-12-07 (first full run, 10,618 cases).**
  - Added: deferral discovered (which explained why geom drew nothing); Windows edge formula confirmed on the Mac.
  - Added: Pro burst layout; Z_CNTL mapping; SCALE_3D_CNTL factoring; Pro-only ALPHA_TST_CNTL and TEX_CNTL fields.
  - Added: fog-colour format corrected to ARGB; texture upload and TEX_SIZE_PITCH; primitives.
