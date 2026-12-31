# 3D engine

The register manual has **almost nothing** on 3D: its 3D/scaler chapter is
missing. Only a handful of the `_C` context registers are documented **[M]**.
Most of what's here comes from 86Box's Rage 128 3D code **[8]**, which was
checked against real games. The rest comes from the drivers' output **[D]**,
and from comparing Mac OS 9 RAVE rendering against a real card **[H]**.

ATI's software development guide **[S]** names most 3D state fields and their
values, but gives almost no bit positions. Where it adds something, it's
tagged here; where it disagrees, the conflict is in
[open-questions.md](open-questions.md). How a triangle is set up and where it
lands, textures, the pixel pipeline and Z have been probed on the card
(pcipoke's `rage128_3d_*.py`) and are tagged **[H]**.

Primitives reach the engine only through the CCE (3D_RNDR_GEN_PRIM and
3D_RNDR_GEN_INDX_PRIM). The state they use is in registers, written with
Type 0 packets beforehand.

## Context registers

| Addr | Name | Source |
|------|------|--------|
| 0x071C | PM4_VC_FPU_SETUP | [D] |
| 0x1800 | TEX_CNTL: TEX_CNTL_C (0x1C9C) by another address **[H]**. Mac OS X enables blending for its cursor here | [D] |
| 0x1804 | ? (the emulation calls it TRI_LIN_CNTL; unconfirmed, not in the manual) | [D] |
| 0x1968 | TEX_PALETTE_WR_INDEX (name assumed) | [D] |
| 0x196C | TEX_PALETTE_WR (name assumed) | [D] |
| 0x1A00 | SCALE_3D_CNTL | [D] |
| 0x1A0C | COMPOSITE_SHADOW_ID: 24-bit count of 3D primitives. A GUI soft reset leaves it alone **[H]** | [M] |
| 0x1A24 / 0x1A28 | CLR_CMP_CLR_3D / CLR_CMP_MSK_3D | [M] |
| 0x1A40–0x1A9C | The interpolators' steps and starts, see "Gradient rectangles" in [2d-engine.md](2d-engine.md) and [The setup engine's registers](#the-setup-engines-registers-h). Not writable while SCALE_3D_FN is 0 | [H] |
| 0x1AA0–0x1AB4 | The same for Z | [H] |
| 0x1B00–0x1BC0, 0x1BE8–0x1BFC | The setup engine's vertices, see [The setup engine's registers](#the-setup-engines-registers-h) | [H] |
| 0x1820 / 0x1824 | DESTINATION_3D_CLR_CMP_VAL / _MSK | [M] |
| 0x1BC4 | SETUP_CNTL | [D] |
| 0x1BC8 | SOLID_COLOR: the colour of solid shading | [D] [H] |
| 0x1BCC | WINDOW_XY_OFFSET | [D] |
| 0x1BD4 | SETUP_CNTL_PM4: another way to write SETUP_CNTL (see below) | [D] [H] |
| 0x1C80 | DST_PITCH_OFFSET_C (also loads the 2D DST_PITCH_OFFSET) | [M] |
| 0x1C84 | DP_GUI_MASTER_CNTL_C (also loads the 2D GMC) | [M] |
| 0x1C88 / 0x1C8C | SC_TOP_LEFT_C / SC_BOTTOM_RIGHT_C (also load the 2D scissor) | [M] |
| 0x1C90 | Z_OFFSET_C | [D] |
| 0x1C94 | Z_PITCH_C | [D] |
| 0x1C98 | Z_STEN_CNTL_C | [D] |
| 0x1C9C | TEX_CNTL_C | [D] |
| 0x1CA0 | MISC_3D_STATE_CNTL_REG | [M] |
| 0x1CA4 / 0x1CA8 | TEXTURE_CLR_CMP_CLR_C / _MSK_C: not used by the GL **[H]** | [D] |
| 0x1CAC | FOG_COLOR_C | [D] |
| 0x1CB0 | PRIM_TEX_CNTL_C | [D] |
| 0x1CB4 | PRIM_TEXTURE_COMBINE_CNTL_C | [D] |
| 0x1CB8 | TEX_SIZE_PITCH_C | [D] |
| 0x1CBC–0x1CE4 | PRIM_TEX_0..10_OFFSET_C | [D] |
| 0x1D00 | SEC_TEX_CNTL_C | [D] |
| 0x1D04 | SEC_TEX_COMBINE_CNTL_C | [D] |
| 0x1D08–0x1D30 | SEC_TEX_0..10_OFFSET_C | [D] |
| 0x1D34 | CONSTANT_COLOR_C (ARGB8888) | [M] |
| 0x1D38 / 0x1D3C | PRIM / SEC_TEXTURE_BORDER_COLOR_C | [D] |
| 0x1D40 | STEN_REF_MASK_C | [D] |
| 0x1D44 | PLANE_3D_MASK_C (feeds DP_WRITE_MSK) | [M] |

Writes to 0x1C80–0x1C8C also load the 2D engine's destination, GUI master
control and scissor. Mac OS X sets up its 2D blits through them alone **[D]**.
See [2d-engine.md](2d-engine.md).

**The two engines share these registers [H].** It works the other way round too: a 2D
write to the destination offset, pitch, datatype, ROP or a scissor edge, or a GMC
that loads defaults, moves what 3D draws. DP_WRITE_MASK and PLANE_3D_MASK_C
are one register with two addresses. Nothing seen so far depends on it: in 79,000
draws captured from Chess, Nanosaur and Unreal the two always agreed.

> **Write protection [M]:** MISC_3D_STATE_CNTL_REG SCALE_3D_FN (bits 9:8) is 0
> at reset. While it's 0, many 3D, scaler and setup registers are **not
> writable**. It doesn't cover 0x1C80–0x1C8C **[H]**. GMC_3D_FCN_EN
> (DP_GUI_MASTER_CNTL bit 27) clear also forces SCALE_3D_FN off **[H]** (and
> Z_EN and STENCIL_EN **[M]**), so every 2D GMC write switches 3D off until
> the driver writes SCALE_3D_FN again. Nothing 3D is drawn until then **[H]**.
> The emulation models no protection but the fog table's.
>
> On the card very little is protected **[H]**: only **SOLID_COLOR**,
> **WINDOW_XY_OFFSET**, the interpolators from 0x1A40 on (and the fog table, see "Table fog") ignore writes while
> SCALE_3D_FN is 0. SETUP_CNTL and the whole context block 0x1C98–0x1D44 take
> them.

### Shared fields and readback **[H]**

- **SCALE_3D_CNTL and MISC_3D_STATE_CNTL_REG share fields.** Writing either
  changes both, so either one turns 3D on:

  | Field                 | SCALE_3D_CNTL | MISC_3D_STATE_CNTL_REG |
  |-----------------------|---------------|------------------------|
  | SCALE_3D_FN           | 7:6           | 9:8                    |
  | SCALE_PIX_REP         | 8             | 10                     |
  | ALPHA_COMB_FCN        | 13:12         | 13:12                  |
  | FOG_TABLE_EN          | 14            | 14                     |
  | ALPHA_BLND_SRC / DST  | 19:16 / 23:20 | 19:16 / 23:20          |
  | ALPHA_TEST_OP         | 26:24         | 26:24                  |

  SCALE_PIX_REP can only be read back in SCALE_3D_CNTL.
- **SETUP_CNTL_PM4** writes bits 21:14, 8:7 and 5:3 of SETUP_CNTL, and both read
  back the same. Clear it *before* SETUP_CNTL, as Mac OS 9 does, never after.
- **PLANE_3D_MASK_C** also writes DP_WRITE_MASK.
- **Z_OFFSET_C and Z_PITCH_C** read 0. **PM4_VC_FPU_SETUP** reads back what the
  CCE last wrote; direct writes with the CCE stopped were ignored.

| Register                              | Bits that read back |
|---------------------------------------|---------------------|
| SCALE_3D_CNTL                         | 0xF7FFFFFE          |
| MISC_3D_STATE_CNTL_REG                | 0xC7FF73FF          |
| SETUP_CNTL                            | 0x003FFFFF          |
| Z_STEN_CNTL_C                         | 0x07777076          |
| TEX_CNTL_C                            | 0xFF7FFFBB          |
| FOG_COLOR_C                           | 0x00FFFFFF          |
| PRIM_TEX_CNTL_C                       | 0x03FF7FFE          |
| SEC_TEX_CNTL_C                        | 0x03FFFFFF          |
| PRIM / SEC texture combine            | 0x0E3FFCFF          |
| PRIM / SEC_TEX_n_OFFSET_C             | 0xC3FFFFFF          |
| STEN_REF_MASK_C                       | 0xFFFF00FF          |

SOLID_COLOR, WINDOW_XY_OFFSET, TEX_SIZE_PITCH_C, CONSTANT_COLOR_C,
PLANE_3D_MASK_C, the border colours and the chroma key and mask read back whole.

Bit 8 of the combine registers, COMB_FCN_MSB, isn't among them, and changes
nothing on the GL.

### Mac OS 9's full 3D context load **[D]**

The order the RAVE engine emits a full context in:

1. PC_GUI_CTLSTAT = 0x100 (PURGE_GUI)
2. FLUSH_7 = 0
3. SCALE_3D_CNTL
4. 0x1C80–0x1CAC (12 registers)
5. PRIM_TEX_CNTL_C … TEX_SIZE_PITCH_C
6. PRIM_TEX_0–10_OFFSET_C
7. SEC_TEX_CNTL_C, SEC_TEX_COMBINE_CNTL_C
8. SEC_TEX_0–10_OFFSET_C
9. CONSTANT_COLOR_C … SEC_TEXTURE_BORDER_COLOR_C
10. BRUSH_SCALE ×5
11. BRUSH_Y_X ×35 (a 32-row polygon stipple through BRUSH_DATA0–31)
12. STEN_REF_MASK_C, PLANE_3D_MASK_C
13. SETUP_CNTL_PM4 = 0
14. PM4_VC_FPU_SETUP
15. 0x1804
16. SETUP_CNTL, SOLID_COLOR = 0, WINDOW_XY_OFFSET

## MISC_3D_STATE_CNTL_REG 0x1CA0

On the GL only the bits in 0xC7FF73FF read back **[H]**.

| Bits | Field | Source |
|------|-------|--------|
| 7:0 | REF_ALPHA (alpha test reference) | [M] |
| 9:8 | SCALE_3D_FN: 0 none, 1 scaling, 2 texture/shading | [M] |
| 10 | SCALE_PIX_REP: replicate instead of filter, for the scaler. Doesn't read back on the GL | [M] [H] |
| 13:12 | ALPHA_COMB_FCN: 0 add and clamp, 1 add without clamping (wraps), 2 src − dst and clamp, 3 src − dst without clamping | [M] / [S] / [H] |
| 14 | FOG_TABLE_EN (table fog) | [M] |
| 19:16 | ALPHA_BLND_SRC | [M] |
| 23:20 | ALPHA_BLND_DST | [M] |
| 26:24 | ALPHA_TEST_OP | [M] |
| 31:30 | CLR_CMP_FCN_3D | [M] |

### Blending **[H]**

Factors (SRC/DST, 4 bits):

| Value | Factor |
|-------|--------|
| 0 | zero |
| 1 | one |
| 2 | src colour |
| 3 | 1 − src colour |
| 4 | src α |
| 5 | 1 − src α |
| 6 | dst α |
| 7 | 1 − dst α |
| 8 | dst colour |
| 9 | 1 − dst colour |
| 10 | saturate: min(src α, 1 − dst α) for RGB, 1 for alpha |
| 11 | "both src α": as a source factor, also forces dst = 1 − src α |
| 12 | "both inv src α": as a source factor, also forces dst = src α |

As a destination factor, 11 is 1 − src α and 12 is src α. 13–15, and 10 for the
destination, are reserved. The guide **[S]** has the same codes, but marks 2 and 3
as not applicable to the source factor. They work.

All four channels are 8-bit whole numbers, cut (not rounded) after each product:

- **Factors that add up to 1**, i.e. the pairs 2/3, 4/5, 6/7 and 8/9 either way round:
  `d + ((s − d)·w(fs) >> 8)`, where *fs* is the source's factor and `w(a)` is a + 1, or 0 for 0.
- **All others:** `(s·(fs + 1) >> 8) + (d·(fd + 1) >> 8)`, or the difference, then clamped or
  wrapped by ALPHA_COMB_FCN.
- **16- and 8-bit destinations** are widened to 8 bits by repeating their bits.

Blending only happens when TEX_CNTL_C bit 9 (ALPHA_ENABLE) is set. ONE/ZERO is
just a plain write. Unreal under RAVE draws most of its world with blending
enabled and ONE/ZERO **[D]**.

### Alpha test and depth compare functions

ALPHA_TEST_OP and the Z function use the same 3-bit encoding: 0 never,
1 less, 2 less-or-equal, 3 equal, 4 greater-or-equal, 5 greater, 6 not equal,
7 always **[H]**. The guide's packet appendix lists a different order for
the alpha test **[S]**, which is wrong.

The alpha test compares fragment α (0–255) against REF_ALPHA.

### 3D colour key (CLR_CMP_FCN_3D) **[H]**

It works only with TEX_CNTL_C bit 12 (CHROMA_KEY_ENABLE) set as well. Either one alone does nothing.

| Value | Texels that aren't drawn |
|-------|--------------------------|
| 0     | None |
| 1     | All |
| 2     | Those that **differ** from CLR_CMP_CLR_3D under CLR_CMP_MSK_3D |
| 3     | Those that **match** it |

- **The key is the texel as stored**, alpha included: 16 bits for 565 and 1555, the index for CI8. A key widened to ARGB8888 matches nothing.
- **A mask of 0 matches every texel**, so function 3 then draws nothing and 2 draws everything.
- It tests the nearest texel of unit 0. Unit 1's texels are never keyed.
- **With linear filtering** the nearest texel takes the place of every keyed one, as with the alpha mask (TEX_CNTL_C bit 13). That explains every
  pixel of the test. Between two mip levels it hasn't been tried.
- TEXTURE_CLR_CMP_CLR_C / _MSK_C (0x1CA4 / 0x1CA8) aren't used: their key never rejected anything, with or without a function.
  DESTINATION_3D_CLR_CMP_VAL / _MSK (0x1820 / 0x1824) read 0 after a write and did nothing either.
- **Writing 0x1A20 (SCALE_3D_DATATYPE) can switch the key off.** Values of 4 and 6 cleared CLR_CMP_FCN_3D, so its top two bits are
  probably the same field.

The 2D compare (CLR_CMP_CNTL) also applies to 3D pixels if DP_GUI_MASTER_CNTL_C bit 28 (CLR_CMP_CNTL_DIS) is clear. The destination compare rejects
them properly. The source compare is right in one of the quad's two triangles; in the other each pixel gets the result of its neighbour in the pair.
All Mac captures have CLR_CMP_CNTL 0.

ATI's Windows Direct3D drivers use the 3D key **[8]**, with raw keys (0x07FF for RGB565). Windows 98 leaves function 3 on with key and mask 0 in ordinary
draws, which is harmless as long as bit 12 is off. None of the Mac captures (Chess, Nanosaur, Unreal) uses it.

Source: pcipoke `rage128_3d_pipe.py`, `r128_pipe_keys`, run 20261227-190100.

## TEX_CNTL_C 0x1C9C **[8]/[D]**

| Bit | Field |
|-----|-------|
| 0 | Z_ENABLE |
| 1 | Z_WRITE_ENABLE |
| 3 | STENCIL_ENABLE |
| 4 | TEXMAP_ENABLE (primary texture) |
| 5 | SEC_TEXMAP_ENABLE |
| 7 | FOG_ENABLE |
| 8 | DITHER_ENABLE **[H]** |
| 9 | ALPHA_ENABLE (blending) |
| 10 | ALPHA_TEST_ENABLE |
| 11 | SPEC_LIGHT_ENABLE |
| 12 | CHROMA_KEY_ENABLE: switches on the [3D colour key](#3d-colour-key-clr_cmp_fcn_3d-h) **[H]** |
| 13 | Alpha mask: texels with α = 0 aren't drawn |
| 17:14 | Texture lighting, colour function (TEX_LIGHT_FN) **[H]** |
| 20:18 | Texture lighting, alpha function (ALPHA_LIGHT_FN) **[H]** |
| 21 | Anti-aliasing **[D]** |
| 23 | Flush the texture cache; reads 0 **[D]** |
| 31:24 | LOD bias, signed, in 1/128 of a level, taken off the level **[H]**. Mesa writes 0x3F **[D]** |

**Bit 13 is the name we're least sure of.** The name is borrowed from the
Rage Pro's TEX_AMASK_AEN **[A]**. The *effect* is confirmed on real hardware:
Mac OS 9 cuts out Nanosaur's leaves with it. Those are 1555 textures, with
blending and the alpha test both off. Unreal's masked textures set it too
**[H]**. Like the colour key, it tests the nearest texel of unit 0.

With linear filtering it does more than reject pixels **[H]**: the filter takes the
**nearest texel in place of every texel with alpha 0**. A pixel that is drawn is
therefore opaque, and nothing of the masked texels' colour gets into it. Edges are
hard, even with blending on. That fits 99.9% of the edge pixels on Unreal's
leaves (1555, one level) and every pixel of an ARGB8888 texture.

Between two mip levels, each level is filtered that way on its own. The smaller level's nearest texel
decides whether there's a pixel at all. If the larger level's nearest texel is clear, the pixel is the
smaller level's colour alone **[H]**.

`SCALE_3D_CNTL` 0x1A00 bit 30, TEX_MAP_ALPHA_IN_TEXTURE: when clear, texture
alpha reads as 0xFF *after* the colour key's test **[H]**.

TEX_LIGHT_FN and ALPHA_LIGHT_FN come after the texture combiners **[H]**. They
combine the result (as *f*) with the interpolated colour or alpha (as *x*) by the
[combiner functions](#texture-combiners-h), as in the primary unit; 0 is off.
Functions 11 and 13 are the exception: they give the average of the two.

### Dithering **[H]**

TEX_CNTL_C DITHER_ENABLE turns it on, for 565, 1555 and 332 destinations only.
SCALE_3D_CNTL (0x1A00) has the rest:

| Bit | Field |
|-----|-------|
| 1 | SCALE_DITHER: 0 error diffusion, 1 a table |
| 3 | DITHER_INIT. Diffusion: 1 clears the error at the start of each row, 0 carries it over. Table: 1 turns dithering off while alpha blending |
| 4 | ROUND_EN: adds half a step before colours are shortened. Not alpha, not ARGB4444, and nothing with dithering on |

Dithering comes last, after blending. A channel *v* that keeps *n* bits first becomes sixteenths of a
step:

- red and blue: `s = (v·(2^n − 1) + ((v >> 7) + 1)·2^(n−1) − 1) >> 4`
- green: `s = (v·(2^n − 1) + ((v >> 6) + 1)·2^(n−2) − 1) >> 4`

**Table:** the pixel is `(s + 15 − B) >> 4`, where B is row `y & 3`, column `(x + 2·((y >> 2) & 1)) & 3` of

| 0  | 8  | 2  | 10 |
|----|----|----|----|
| 12 | 4  | 14 | 6  |
| 3  | 11 | 1  | 9  |
| 15 | 7  | 13 | 5  |

**Diffusion:** only along the row, with separate errors for even and odd x (the engine does two pixels
at a time). `s` plus the error is cut to a whole step, and what's cut off is the next error. Pixels
that fail a test, and those left of the scissor, still move the error on. Carried over, it goes from row to row
and from triangle to triangle, and **each row also walks one pixel past the right scissor edge** **[H]**.

With that rule and an error of 0 to start with, all four carried-over pictures of `r128_pipe_dither` (pcipoke
`rage128_3d_pipe.py`, run 20261227-173626) come out exactly, at every pixel of both their triangles **[H]**. The suite
resets the engine before each picture, which probably clears the error **[A]**. Not tried: how far a row walks at a
sloped edge, and rows that are drawn right to left.

Nanosaur and Unreal under Mac OS 9 use error diffusion, carried over. Drawn twice, their pictures differ by a level up or
down at up to 70% of the pixels, and are the same on average **[H]**. That's most likely the error left over from what was
drawn before, not noise **[A]**. As long as that isn't known, pictures from games can only be compared to within a level.

The emulation draws rows in parallel, so with DITHER_INIT 0 it starts each row of a triangle with an error made up from the
position. Averaged over 8×8 pixels, Unreal's scenes are then 0.05 of a level off the card's (rms).

## Vertices

### VC_FORMAT (CCE_VC_FRMT)

Each bit adds fields to every vertex. The order in memory is fixed. Every
field is one dword. Colour components are **IEEE floats, 0.0–1.0** **[H]**,
except the packed ARGB forms. The card multiplies them by **256, cuts to a whole
number and clamps to 0–255** **[H]**. So 1.0 and 255/255 both give 255, and
n/256 gives n. 86Box multiplies by 255 and rounds **[8]**.

| Bit | Field | Dwords |
|-----|-------|--------|
| — | X, Y, Z (float) | 3 |
| 0 | RHW (1/W) | 1 |
| 1 | DIFFUSE_BGR (B, G, R floats) | 3 |
| 2 | DIFFUSE_A (float) | 1 |
| 3 | DIFFUSE_ARGB (packed 8888) | 1 |
| 4 | SPEC_BGR (floats) | 3 |
| 5 | SPEC_F (fog factor, float) | 1 |
| 6 | SPEC_FRGB (packed: fog in 31:24, then RGB) | 1 |
| 7 | S, T (texture set 0) | 2 |
| 8 | S2, T2 (texture set 1) | 2 |
| 9 | RHW2 | 1 |

The order and sizes are confirmed on the card for 18 formats, all of the Mac
OS 9 ones below included **[H]**. The guide gives the same bits and field order **[S]** (it describes
RHW as 1/Z; the drivers send 1/W). Mac OS 9 uses:

- untextured: 0x6, 0x26, 0x36;
- textured: 0x85, 0x87, 0x95, 0x97, 0xA5, 0xB5, …;
- |0x300 for a second texture.

Missing fields default to colour white, specular black and fog factor 1.0
(no fog) **[A]**.

`WINDOW_XY_OFFSET` 0x1BCC is added to every vertex, after its position is cut: X in
bits 31:16 and Y in bits 15:0, both signed, in sixteenths of a pixel **[H]**. If
SETUP_CNTL says 2 sub-pixel bits when it's written, it counts in quarters, so SETUP_CNTL
goes first, as Mac OS 9 has it.

### VC_CNTL (the dword after VC_FORMAT) **[D]**

| Bits | Field |
|------|-------|
| 3:0 | Primitive: 1 points, 2 lines, 3 line strip, 4 triangle list, 5 triangle fan, 6 triangle strip, 7 "type 2" triangles (a list **[H]**; vertex walker only **[S]**) |
| 5:4 | Walk: 1 indexed from the vertex buffer, 2 sequential from the vertex buffer, 3 inline in the packet **[S]** |
| 31:16 | Number of vertices **[S]** |

The guide calls walk 1 PRIM_WALK_IND and walk 2 PRIM_WALK_LIST **[S]**.

- **3D_RNDR_GEN_PRIM (0x25):** walk 3. Vertices follow VC_CNTL in the packet.
- **3D_RNDR_GEN_INDX_PRIM (0x23):** the vertex buffer address comes first. Its lowest three bits are ignored **[H]**. The second
  dword, which the guide calls the vertex count, makes no difference: 6 to 1200 all draw the same 12 vertices **[H]**. The
  card only fetches vertices with bus mastering on, even from VRAM; without it the CCE waits for ever **[H]**.
- **Colours as floats don't work from a vertex buffer.** With DIFFUSE_BGR and DIFFUSE_A in VC_FORMAT the card takes the vertices
  to be four dwords shorter, and draws them in colours left over from before. Packed colours are fine **[H]**. Inline
  vertices take both.
  Walk 2 reads vertices one after another from it. Walk 1 reads 16-bit
  indices from the packet, two per dword, low half first. Mac OS 9 uses walk 1
  ("WALK_LIST" in its terms) **[D]**.
- **Strips:** odd triangles swap their first two vertices, keeping a
  consistent winding **[H]**.
- **Vertices left over** in primitive 7 (4, 5 or 7 of them) hang the CCE until it's reset
  **[H]**. Whether they do in an ordinary list hasn't been tried.
- **Flat shading** by the last vertex takes vertex *i* + 2 for triangle *i*, in
  strips and fans. By the first it takes vertex *i* in a strip, but *i* + 1 in a
  fan, not the shared one **[H]**.
- 0x25 with inline vertices works in every PIO mode, 1, 3, 5, 7 and 15 **[H]**.

## Setup engine

### PM4_VC_FPU_SETUP 0x071C **[8]**

| Bits | Field |
|------|-------|
| 0 | Front face is counter-clockwise |
| 2:1 | Back-face function |
| 4:3 | Front-face function |
| 6:5 | COLOR_FCN: 0 solid, 1 flat, 2 and 3 Gouraud |
| 14 | Flat shading takes the third vertex (else the first) |
| 7 | Sub-pixel bits: 0 two, 1 four **[D]**. Has to match SETUP_CNTL bit 19, or triangles come out at 4 times their position **[H]** |
| 8 | 3D mode **[D]** |
| 9 | TRAP_BITS_DISABLE **[D]** |
| 15 | Vertex positions: 0 cut, 1 rounded to nearest **[D]** |
| 18 | Draw every face solid |

Face functions: 0 cull, 1 points, 2 lines, 3 solid. The guide **[S]** gives the
same, with 3 as "reverse area and draw solid", and confirms the front-face
bit (0 clockwise, 1 counter-clockwise), the COLOR_FCN values (0 solid, 1 flat,
2 Gouraud) and the flat-shading vertex (0 first, the D3D convention; 1 third,
the OpenGL one).

On the card the culling, front-face bit and flat-shading vertex work as above
**[H]**. "Counter-clockwise" is as seen on the screen, with Y pointing down.

The "first" vertex is Direct3D's: for triangle *i* of a strip it's *v[i]*, the oldest one, also where the
winding is swapped. For triangle *i* of a fan it's *v[i + 1]*, not the middle. The third is always the newest **[H]**.

### SETUP_CNTL 0x1BC4 **[8]**

| Bits | Field |
|------|-------|
| 5:3 | COLOR_FCN: 0 solid, 1–3 flat from vertex 0, 1 or 2, 4 Gouraud **[D]**. Has no effect on packets: see below |
| 9 | TEXTURE_ST_DIRECT: the driver has already multiplied S and T by RHW; the setup engine shouldn't **[H]** |
| 19 | Sub-pixel bits: 0 two, 1 four **[H]**. Mac OS 9 uses two, Mac OS X's OpenGL four **[D]** |

**Drawing changes this register [H].** The vertex walker writes its own
COLOR_FCN, made from PM4_VC_FPU_SETUP: 0 for solid, 3 for flat by the last vertex,
4 for Gouraud. So whatever the driver puts there is lost, and Gouraud triangles
with COLOR_FCN 0–3 still come out as Gouraud. 86Box flattens them for 1–3 **[8]**.

To use 3D at all, the guide **[S]** sets MISC_3D_STATE_CNTL_REG SCALE_3D_FN to
2 first, as the manual's write protection requires.

**Shading:**

- *solid* uses **SOLID_COLOR** **[H]**, not CONSTANT_COLOR_C as the guide **[S]**
  and 86Box **[8]** have it;
- *flat* uses the chosen vertex's colour, but the fog factor is still
  interpolated;
- *Gouraud* interpolates everything.

**Perspective:** S and T are divided per pixel by the interpolated RHW, unless
PRIM_TEX_CNTL_C bit 14 (PERSPECTIVE_DIS) is set. Unless TEXTURE_ST_DIRECT is
set, the setup engine first multiplies the vertex S/T by RHW **[8]**. All of
this holds on the card **[H]**. With PERSPECTIVE_DIS set it interpolates S and T as
sent: they aren't multiplied by RHW, even with TEXTURE_ST_DIRECT clear **[H]**.
Against exact arithmetic 99.9% of the texels in a strongly
foreshortened triangle are right, and the rest are one off.

### Scissor and rasterisation

The 3D scissor is SC_TOP_LEFT_C / SC_BOTTOM_RIGHT_C, inclusive, clamped to
0–4095 **[A]**. The 2D aux scissors (AUX_SC_CNTL) also apply. The Linux DRM
uses them for cliprects **[D]**.

On the card **[H]**:

- vertex X and Y are **cut to 1/16 pixel with 4 sub-pixel bits and to 1/4
  pixel with 2, toward zero**: negative positions move right and down. With
  PM4_VC_FPU_SETUP bit 15 set they're rounded to nearest instead.
  So under Mac OS 9 edges, colours, textures and Z are all a little off the
  exact positions;
- a pixel is drawn if its **centre** (+0.5, +0.5) is inside. This gives every
  pixel of 16 random triangles, and no other sample point does. Mesa adds 1/8 pixel
  to Y **[D]**; the card doesn't need it;
- interpolated colours are the plane through the three vertices at the pixel's
  centre, **cut down** to a whole number, to within 0.01 of a level.

- a centre **exactly on an edge** is drawn on a triangle's left and top edges and
  not on the others (the usual top-left rule). With quarter pixels that comes up
  all the time.

Unreal under Mac OS 9 puts the picture's left and top edges at 0.5001. Cut to 0.5, that's
exactly on the first column's and row's centres, which are drawn. With uncut positions
that column and row are never drawn, and old pixels show there as coloured strips.

With these rules a software model gives the card's Z buffer at every pixel, to
within one step, in eight pictures from Nanosaur (640 pixels wide, Z16) and one from Chess
(Z24, to within 16 steps). The emulation uses full float positions instead.

### Lines, points and wireframe **[H]**

From 454 lines, every pixel of which these rules give (pcipoke, `rage128_3d_geom.py`):

- Lines follow OpenGL's **diamond exit rule**, on positions cut like a triangle's. Along
  the longer axis (X at 45 degrees) a pixel is drawn if the line passes its middle, or
  starts inside its diamond (|dx| + |dy| < 1/2 from the centre), and doesn't end inside it.
- On the other axis it's the pixel the line is in at that middle. Exactly between two it's the
  one with the lower number, but the higher one if the line is level or upright.
- SETUP_CNTL bit 18 (SU_POLY_LINE_NOT_LAST) makes no difference: the last pixel isn't added
  either way. A line strip is the same as its lines one by one.
- Colours go in equal steps: the first pixel has the first vertex's colour, each further one
  (difference / length along the longer axis) more, cut to a whole number.
- A point is the one pixel it's in.
- Triangles with a face function of 1 or 2 are exactly their three points or lines.

### Raster operations and polygon stipple **[H]**

The ROP3 in DP_GUI_MASTER_CNTL_C (bits 23:16) **applies to 3D**: the finished pixel is the
source, the picture the destination and the 2D engine's brush the pattern. So
PATCOPY draws the brush instead of the triangle's colour, and 0x3C XORs the two. All the captures
from Mac OS 9 and Mac OS X have 0xCC, a plain copy.

A polygon stipple is brush type 9 (32×32 mono, leave-alone) with BRUSH_DATA0–31 as
its rows. **It only works with a ROP that uses the pattern.** With 0xCC the polygon comes out
solid, whatever else is set. Mesa's r128 driver sets just that **[D]**, so its
stipple can't have worked.

All the brush types draw as they do in 2D: triangles go by the place on the screen; lines take the
pattern along their length, starting over for each line; a point takes its first
pixel. The bits are in the 2D brush's order: for column *x*, bit `(x & ~7) | (~x & 7)` of the row,
the first row on top.

BRUSH_Y_X moves it as in 2D: X in bits 4:0 and Y in bits 12:8 are added to the place on the
screen, and bits 20:16 and 28:24 do nothing on triangles. Mac OS 9 has code that rewrites BRUSH_Y_X for every
primitive as the stipple origin, with Y in bits 20:16, and loads the rows bottom first **[D]**; that Y has no
effect.

## Texture units

There are two units, primary and secondary. Their registers are the same.

### PRIM_TEX_CNTL_C 0x1CB0 / SEC_TEX_CNTL_C 0x1D00 **[8]**

| Bits | Field |
|------|-------|
| 0 | Secondary unit only: read the second S/T set (S2/T2) |
| 3:1 | MIN_BLEND (minification filter) |
| 6:4 | MAG_BLEND (magnification filter) |
| 7 | MIP_MAP_DISABLE |
| 9:8 | Wrap mode for S |
| 12:11 | Wrap mode for T |
| 14 | PERSPECTIVE_DISABLE (read from the primary unit) |
| 19:16 | Texture datatype |
| 25:24 | Palette entry format for indexed textures: 0 RGB565, 1 ARGB1555, 2 ARGB4444, 3 the last two ORed together, alpha 255 **[H]** |

MIN_BLEND values:

| Value | Filter |
|-------|--------|
| 0 | Nearest |
| 1 | Linear |
| 2 | Nearest, in one mip level |
| 3 | Linear, in one level |
| 4 | Nearest, blended between two levels |
| 5 | Trilinear |

All of them are checked **[H]**.

MAG_BLEND: odd values are linear and even ones nearest, in both units **[H]**. 86Box also makes 2 linear in the
secondary unit **[8]**, which is wrong. Unreal under Mac OS 9 writes 5 **[D]**.

The guide **[S]** agrees on MIN_BLEND 0–3 and 5 and on MAG_BLEND (even
nearest, odd bilinear), but calls MIN_BLEND 4 "1×1 filtering", which it isn't.
Values 2–5 need mipmapping on. Textures are powers of two up to
1024 on a side, and may be rectangular.

The secondary unit does nothing while the primary one is off **[H]**.

Wrap modes: 0 wrap, 1 mirror, 2 clamp, 3 border colour (from
*_TEXTURE_BORDER_COLOR_C) **[S]**. Mode 3 isn't "border colour everywhere outside", though: it's OpenGL's
old GL_CLAMP **[H]**. S and T are held to 0 to 1, so nearest filtering never shows the border colour, and
bilinear filtering blends in up to half of it at the edge, and the same amount everywhere beyond. At S or T = 0
that's 8/16. At 1 it's 7/16, as the coordinate stops just below 1 (measured with *Q* = 1).
Mirroring happens to the coordinate before the filter looks at it.

The border colour register, by texture datatype **[H]**:

| Textures               | 31:24 | 23:16 | 15:8 | 7:0 |
|------------------------|-------|-------|------|-----|
| ARGB 8888              | A     | R     | G    | B   |
| Y8, YUV 4:2:2 and AYUV | A     | Y     | U    | V   |

That isn't the order of an AYUV texel (A, V, Y, U). The border's Y, U and V are blended with the texels' before the
conversion to RGB, so a Y8 texture's edge is only grey if U and V are 0x80: a border of 0 turns it green. The guide has
RGBA8888 for RGB textures and AYUV for YUV ones **[S]**. pcipoke `rage128_3d_tex.py`, `r128_tex_border`, run 20261231-131131.

The guide also names PRIM_TEX_WRAP_S and
_T fields that turn on cylindrical wrapping, without positions **[S]**.

### TEX_SIZE_PITCH_C 0x1CB8 **[8]**

Bits 15:0 are for the primary unit, bits 31:16 for the secondary. Each half
is:

| Bits | Field |
|------|-------|
| 3:0 | TEX_PITCH: log2 width of the largest level (also its pitch, in texels) |
| 7:4 | TEX_SIZE: log2 of the larger side |
| 11:8 | TEX_HEIGHT: log2 height |
| 15:12 | TEX_MIN_SIZE: log2 of the smallest level present |

### Mip level layout **[8]** (Mac OS X calls it "reverse order")

The 11 offset registers (`*_TEX_0..10_OFFSET_C`) hold one level each. The
**largest** level is in slot `TEX_SIZE − TEX_MIN_SIZE`, and each lower slot
holds the next smaller level, down to TEX_MIN_SIZE in slot 0.

This is right on the card, for single levels and full chains **[H]**. So a full
chain from 256×256 to 1×1 puts the base level in `TEX_8_OFFSET`
and the 1×1 level in `TEX_0_OFFSET`. Each level's pitch equals its width.

Only slots the filter can actually select are fetched. Unreal under Mac OS 9
leaves garbage such as 0x4EBA0098 in PRIM_TEX_0_OFFSET_C (which looks like a
system memory address), because it doesn't mipmap **[D]**.

A level's rows are as many bytes as it is wide, however small it is, down to one texel **[H]**.

Offset bits 25:0 are the card address (bit 25 set means GART memory). Bit 31 selects tiles, the same as
in 2D and with the same swap of every other row (see [pci-and-apertures.md](pci-and-apertures.md)),
whatever bit 30 is **[H]**. Bit 30 alone gives the same 1 KB tiles in the same places, but filled differently: with
blocks of 64 bytes, row by row, each holding 8x8 texels at 8 bpp, 8x4 at 16 bpp and 4x4 at 32 bpp **[H]**. Nothing is
known to use that.

### Level of detail **[H]**

With *S* and *T* as planes to be divided by *Q* (RHW), in texels of the largest level:

```
n     = largest of |dS/dx·Q − S·dQ/dx|, |dT/dx·Q − T·dQ/dx| and the same for dy
level = lg(n) − 2·lg(Q) − bias / 128
```

`lg` is the exponent plus the mantissa less one, so it's exact at powers of two and up to 0.09 low between them. The level is rounded
**up** to a sixteenth, after losing about a thousandth.

- Below 0 the texture is magnified (MAG_BLEND). From 0 on it's MIN_BLEND's.
- MIN_BLEND 2 and 3 round up to a whole level, so anything over 1 texel a pixel already takes the second one. Mesa's bias of 0x3F
  makes up for half a level.
- MIN_BLEND 4 and 5 blend in sixteenths, rounded to nearest.
- It's the largest single number, not the longer of the two steps: a texture turned by 45° is up to half a level sharper.

### Bilinear filter **[H]**

Weights have four bits. With *a*, *b* above and *c*, *d* below, and *x*, *y* from 0 to 15:

```
p = (a·(16 − x) + b·x + 4) >> 3
q = (c·(16 − x) + d·x + 4) >> 3
result = (p·(16 − y) + q·y + 16) >> 5
```

Texels are widened to 8 bits a channel first, by repeating their top bits, and indexed ones are looked up first.
Y8 and the YUV formats are the other way round **[H]**: Y, U and V are blended, and then converted. With 4:2:2, each texel has its own
pair's chroma. The 2D scaler does the same with 4:2:2.

1 / *Q* comes out slightly low: 1 − 2^-18 for *Q* = 1. So a coordinate exactly on a sixteenth of a texel gets the weights of the one
before, and a texture drawn 1:1 with bilinear filtering is blurred by a sixteenth of the neighbouring texels.

### Texture datatypes

| Value | Format | Bits |
|-------|--------|------|
| 0 | VQ; S3TC on the Rage 128 Pro. See below | — |
| 1 | CI4: a byte a texel, with the index in the low nibble **[H]**, as the 2D scaler has it | 8 |
| 2 | CI8 | 8 |
| 3 | ARGB 1555 | 16 |
| 4 | RGB 565 | 16 |
| 5 | RGB 888: not supported. A byte a texel, in blue, and the rest 0 **[H]** | — |
| 6 | ARGB 8888 | 32 |
| 7 | RGB 332 | 8 |
| 8 | Y8: luma, converted as below **[H]** | 8 |
| 9 | RGB8: grey, and the same value in alpha **[H]** | 8 |
| 10 | Alpha in the high byte, palette index in the low one **[H]** | 16 |
| 11 | YUV 4:2:2, bytes Y0 U Y1 V in memory **[H]** | 16 |
| 12 | YUV 4:2:2, bytes U Y0 V Y1 in memory **[H]** | 16 |
| 13 | **AI88**: alpha in the high byte, intensity in the low byte **[H]**. 86Box found it in Serious Sam **[8]**. The guide's scaler formats list it as alpha and grey, 8:8 **[S]**, though its texture table leaves 13 out | 16 |
| 14 | AYUV: alpha 31:24, V 23:16, Y 15:8, U 7:0 **[H]** | 32 |
| 15 | ARGB 4444 | 16 |

**Datatype 0:** the guide calls it 2 bpp VQ, "not supported in the initial part" **[S]**. No driver 86Box has seen uses that, and its codebook format is
unknown. ATI's Windows 98 Direct3D driver uses datatype 0 for S3TC, with the block type in PRIM/SEC_TEX_CNTL_C bits 27:26: 1 DXT1, 2 DXT2/3,
3 DXT4/5 **[8]**. **The GL has no S3TC:** all four values of those bits give the same picture, in both units, and it isn't S3TC **[H]** (pcipoke
`rage128_3d_tex.py`, `r128_tex_s3tc`, run 20261227-190100). It came with the Rage 128 Pro. None of the Mac captures uses datatype 0.

YUV is converted to RGB like this **[H]**, exact for all 16384 pixels tried, with Y held to 16–235 and U and V to 16–240 first:

```
y = (74·(Y − 16) + 32) >> 6
R = y + (100·(V − 128) >> 6)
G = y − (25·(U − 128) >> 6) − (52·(V − 128) >> 6)
B = y + 2·(U − 128)
```

Textures are read from memory, not through the pixel cache. What the CPU has just written may still be in that cache, and has to be flushed out
(PC_NGUI_CTLSTAT) before a texture shows it **[H]**.

### Texture palette

Palettised textures read a 256-entry palette. Each entry's low 16 bits hold a
colour in the format given by bits 25:24 of the unit's control register.

Two ways to load it:

- the CCE LOAD_PALETTE packet (0x2C);
- registers 0x1968 / 0x196C: write a start index to 0x1968, then stream
  entries to 0x196C, which auto-increment **[D]**.

The palette keeps 16 bits an entry. Bits 13:12 of 0x1968 say how each 32-bit write
is turned into them **[H]**:

| 13:12 | Stored entry                                    |
|-------|-------------------------------------------------|
| 0     | The low 16 bits as written                      |
| 1     | ARGB8888 cut to RGB565 (what LOAD_PALETTE uses) |
| 2     | ARGB8888 cut to ARGB1555                        |
| 3     | ARGB8888 cut to ARGB4444                        |

**The palette shares its memory with the texture cache [H].** Entries written while the source
datatype isn't a palette format are lost, and pixels then show texels of earlier pictures. So set the
datatype first, as LOAD_PALETTE does. Drawing with another format in between overwrites part of the palette.
Seen with the 2D scaler (pcipoke `rage128_2d_scaler.py`, run 20261228-082859).

Mac OS 9 writes **0x2000** before streaming, so its entries should be ARGB8888, kept
as ARGB1555. The entry number is the low byte, and wraps past 255 **[H]**.

On chip family 0x512, Mac OS 9 rewrites TEXTURE_CLR_CMP_MSK_C after every
palette entry, presumably an erratum workaround **[D]**.

## Texture combiners **[H]**

PRIM_TEXTURE_COMBINE_CNTL_C (0x1CB4) and SEC_TEX_COMBINE_CNTL_C (0x1D04):

| Bits  | Field                                  |
|-------|----------------------------------------|
| 3:0   | COMB_FCN (colour function)             |
| 7:4   | COLOR_FACTOR                           |
| 8     | COMB_FCN_MSB. Does nothing on the GL   |
| 13:10 | INPUT_FACTOR                           |
| 17:14 | ALPHA_COMB_FCN                         |
| 21:18 | ALPHA_FACTOR                           |
| 27:25 | INPUT_FACTOR_ALPHA                     |

Measured with pcipoke `rage128_3d_pipe.py`, runs 20261227-173626 and -174713. The factor codes are those
of the guide **[S]**; 86Box's extra ones **[8]** don't exist.

| Field              | Codes                                                                                      |
|--------------------|--------------------------------------------------------------------------------------------|
| COLOR_FACTOR (*f*) | 4 texture, 5 1 − texture, 6 texture α, 7 1 − texture α                                     |
| INPUT_FACTOR (*x*) | 2 constant, 3 constant α, 4 vertex colour, 5 vertex α; secondary unit: 8 previous, 9 previous α |
| ALPHA_FACTOR       | 6 texture α, 7 1 − texture α                                                               |
| INPUT_FACTOR_ALPHA | 1 constant α, 2 vertex α; secondary unit: 4 previous α                                     |

*Previous* is the primary unit's result. Reserved codes give 0 in the primary unit. In the secondary unit reserved
factors mostly give the texel.

Channels are 8-bit whole numbers. Results are clamped to 0–255. `w(a)` is a + 1, or 0 for 0.

| Function    | Colour                                                                                  |
|-------------|-----------------------------------------------------------------------------------------|
| 0           | "Disable": the texel in the primary unit, the previous result in the secondary          |
| 1           | *f*                                                                                     |
| 2           | *x*                                                                                     |
| 3 / 4 / 5   | `f·(x + 1) >> 8`, `>> 7`, `>> 6` (modulate, ×2, ×4)                                      |
| 6           | *f* + *x*                                                                               |
| 7           | *f* + *x* − 128                                                                         |
| 14          | 2·(*f* + *x* − 128)                                                                     |
| 8 / 9 / 10  | `x + (((f − x)·w(α) + 128) >> 8)`: α from the vertex, the texel or the constant          |
| 12          | the same with the previous α (primary unit: the texel's)                                |
| 15          | the same with the constant colour, channel by channel                                   |
| 11          | `f + ((x·h(255 − texture α) + 128) >> 8)`                                               |
| 13          | `f + ((x·h(texture α) + 128) >> 8)`, as in the guide                                    |

`h(b)` is *b* without its lowest bit, and 256 from 254 on.

**Alpha** has the same functions 0–7 and 14. All the others are one: `x + ((f − x)·w(x) >> 8)`, a blend by *x* itself.
In the secondary unit with the previous α as *x* they give half of *f*.

## Per-pixel order

1. 3D scissor
2. Stipple
3. Aux scissors
4. Depth read and test. With no stencil, a failed test exits here
5. Each enabled texture unit:
   - sample, then apply the alpha mask and the colour key
     (unit 0, nearest texel);
   - force α if TEX_MAP_ALPHA_IN_TEXTURE is clear;
   - combine
   - texture lighting, after the last unit
6. **Specular add** (if SPEC_LIGHT_ENABLE). The sum isn't clamped before fog **[H]**
7. **Fog**: `F + ((colour − F)·w(f) >> 8)`, then clamp **[H]**. *F* is FOG_COLOR_C, and
   *f* the interpolated SPEC_F (255 is no fog) or the table's. Mac OS 9 computes the factor on
   the CPU for every fog mode **[D]**
8. Alpha test
9. Stencil test and update
10. Blend
11. Dither, or cut to the destination format, apply the write mask, write
12. Z write. On a card it needs Z_ENABLE, and PLANE_3D_MASK_C can stop it;
    see [Depth and stencil](#depth-and-stencil-8a) **[H]**

The destination is DST_PITCH_OFFSET_C (same packing as DST_PITCH_OFFSET). Its
format is DP_GUI_MASTER_CNTL_C bits 11:8.

**Table fog**: MISC_3D_STATE_CNTL_REG FOG_TABLE_EN selects it
**[M]**. The factor comes from a 256-entry table of 8-bit values, indexed by
the interpolated **Z**, not W, and 255 leaves the pixel unfogged **[S]**. Load
it by writing the start index to FOG_TABLE_INDEX (0x1A14), then the entries to
FOG_TABLE_DATA (0x1A18). The index advances after each write **[S]**; the
addresses come from captured Windows 98 Direct3D traffic **[8]**. The fog
colour is FOG_COLOR_C (0x1CAC, RGB888).

The chip has no built-in curve. The Windows 98 Direct3D driver writes all 256
entries from index 0, with the application's fog curve worked into the values,
and never writes FOG_3D_TABLE_START, _END or _DENSITY (0x1810–0x1818) **[8]**.
The Rage 128 Pro guide's revision history lists those three as removed
**[P]**. The Mac OS 9 driver doesn't use table fog: it computes vertex fog on
the CPU for every fog mode **[D]**.

On the card **[H]** (pcipoke `rage128_3d_fog.py`, run 20261215-092351):

- **FOG_TABLE_DATA reads back** the entry at FOG_TABLE_INDEX, in bits 7:0
  (the rest read 0). Reads don't move the index. FOG_TABLE_INDEX reads back
  its 8 bits.
- **Writes** keep bits 7:0 of the value and advance the index by one,
  wrapping from 255 to 0 (256 writes from 0 leave it at 0).
- **SCALE_3D_FN = 0** (MISC_3D_STATE_CNTL_REG bits 9:8, its reset value)
  blocks the table: FOG_TABLE_DATA writes are dropped, though they still
  advance the index, and FOG_TABLE_DATA reads return entry (index & 1)
  whatever the index (entries 0 and 1 alternate through the table). The
  index itself can be written. With SCALE_3D_FN = 2 everything works as
  above. So a driver has to set SCALE_3D_FN before loading the table, and
  any DP_GUI_MASTER_CNTL write with bit 27 clear in between clears it again.
- **Power-on contents:** not a fog curve and not 0xFF. After a PCI reset with
  nothing having written the table since the card was powered up, it held
  164 different values with no pattern (3 zeros, no 0xFF), which looks like
  uninitialised RAM. After a cold power-up (run 20261215-092906) it held
  nearly the same garbage again: 153 of 256 entries equal, 130 of 2048 bits
  different. That is how SRAM powers up (each cell mostly settles the same
  way, some don't), so the power-on contents are undefined; any fill will do
  for an emulation.
- **A PCI reset leaves the table alone** (a PC reset through port 0xCF9,
  run 20261215-092729: all 256 entries as last written).
- **A GUI soft reset** (GEN_RESET_CNTL SOFT_RESET_GUI) leaves the table alone.

- **Z to entry:** Z·256, with four bits of fraction and the rest cut, blends two neighbouring entries:
  `(T[i]·(16 − fr) + T[i+1]·fr + 8) >> 4`. The last entry is blended with entry 254:
  with 255 in entry 255 and 0 in the rest, the factor rises to 255 at Z = 255/256, then falls to 16 just below 1.0
  (run 20261230-134713). It's the interpolated Z, whatever the Z buffer's depth. The factor replaces the vertices'
  (pcipoke `rage128_3d_pipe.py`, run 20261227-173626).
- **Z is limited to 0–1 at the vertices**, not in each pixel. Colours, specular colour and fog factors are too.

86Box fills the table with 0xFF at reset, has no read path, and indexes it with Z × 255 **[8]/[A]**.

## Depth and stencil **[8]/[A]**

### Z_STEN_CNTL_C 0x1C98

On the GL only the bits in 0x07777076 read back **[H]**: bit 0 doesn't.

| Bits | Field |
|------|-------|
| 2:1 | Z_PIX_WIDTH: 0 = 16-bit Z; 1 = 24-bit Z with 8-bit stencil in the top byte; 2 = 32-bit Z; 3 = nothing is written. With the stencil on, 2 and 3 are the same as 1 **[H]** |
| 6:4 | Z test function (encoding above) |
| 14:12 | Stencil function |
| 18:16 | Stencil-fail operation |
| 22:20 | Z-pass operation |
| 26:24 | Z-fail operation |

Stencil operations **[H]**: 0 keep, 1 zero, 2 replace, 3 increment
(saturating), 4 decrement (saturating), 5 invert. The unused codes combine
two of those bit by bit: 6 gives decrement OR replace, 7 gives invert OR
increment. Don't use the stencil with 16-bit Z: it writes 32-bit words over it.

What a card does with Z24 S8 and an ARGB8888 picture **[H]**:

- Z is the interpolated value times 2^16 (Z16) or 2^24 (Z24), cut. See
  [How Z is interpolated](#how-z-is-interpolated-h).
- The functions are in OpenGL's order and compare new against stored: Z LESS
  fails for equal Z, and stencil LESS passes if (reference AND mask) is less
  than (stored AND mask).
- **Z is only written with the test on.** Z_WRITE_ENABLE without Z_ENABLE does
  nothing, as OpenGL has it.
- The stencil needs neither: without Z_ENABLE the operation is the one for Z
  passed.
- **PLANE_3D_MASK_C can switch off the Z buffer's writes.** Z and stencil are
  written, whole, if any bit is set in the byte that masks the pixel's top
  byte: bits 31:24 for ARGB8888, 15:8 for RGB565 and ARGB1555. If they're all
  0, neither is, whatever the other bits say. The Z buffer's width makes no
  difference, and the tests still work. So a driver that masks off all colour,
  or only the alpha of an ARGB8888 picture, gets no Z or stencil either.
- Mac OS X's Chess marks its board in the stencil with a plane mask of 0, to
  draw the pieces' reflections there. Drawn by a card from the packets the
  emulation got, the mark isn't written and there are no reflections; with the
  mask open and nothing else changed, it is. The emulation writes the mark and
  shows them. Not looked at on a real Mac yet.

The guide **[S]** gives the same operation codes (without saying whether
increment and decrement saturate) and the compare as (reference AND mask)
against (stored value AND mask). It describes the stencil as the top 8 bits
of a 32-bit word holding 24-bit Z in the low bits, and Z_PIX_WIDTH 2 as a
32-bit Z buffer, which is right. Z width doesn't have to match the
colour buffer. TEX_CNTL_C Z_ENABLE turns the test on and the guide's Z_MASK
(Z_WRITE_ENABLE) turns writes on.

`STEN_REF_MASK_C` 0x1D40: reference in 7:0, compare mask in 23:16, write mask
in 31:24.

`Z_OFFSET_C` 0x1C90 is the buffer base.

`Z_PITCH_C` 0x1C94 is the pitch in units of 8 pixels, **including bit 0**
**[H]**. Bit 16 means a tiled Z buffer (laid out as in 2D; see
[pci-and-apertures.md](pci-and-apertures.md)).

86Box ignores bit 0 of the pitch **[8]**. That's wrong for the Mac OS X GL
driver, which uses odd pitches **[D]**. Chess in a window 374 pixels wide gets
Z_PITCH_C = 0x2F (376 pixels), matching its colour buffer, and clears the Z
buffer at that pitch. Read at 368 pixels instead, the two pixels past the end
of every cleared row land inside the window, 8 pixels further along on each
row and wrapping every 46 rows. They keep a Z of 0, reject everything drawn
there, and show as dashed lines along the board. The real card shows none.
The emulation now takes 10 bits of pitch.

### How Z is interpolated **[H]**

From pcipoke `rage128_3d_depth.py` (run 20261227-182721), `rage128_3d_interp.py` (run 20261228-121444) and the captured
scenes. Done this way, all 14 million Z values in 48 scenes from Unreal, Nanosaur and Chess are the card's.

1. The vertices' Z is limited to 0–1, multiplied by 2^24 and cut. 1.0 becomes 0xFFFFFF. That goes for 16- and 32-bit Z too.
2. The origin is the top vertex. The slopes come from the two sides from there, (x1, y1, z1) and (x2, y2, z2):
   `s = 1 / (x1·y2 − x2·y1)`, then `dz/dx = z1·(y2·s) − z2·(y1·s)` and `dz/dy = z2·(x1·s) − z1·(x2·s)`. The area, `s` and the
   four sides times `s` are cut to a float's 24 significant bits.
3. Each of the four products with z1 or z2 is cut towards zero to whole multiples of 2^-44, before the subtraction.
4. The step across is kept with its sign changed if the edge from the top to the bottom vertex goes left.
   16-bit Z uses only the upper of the two registers, so its steps are cut downwards to whole multiples of 2^-27, and dz/dx
   upwards if that edge goes left.
5. Z at a pixel is the plane at its centre, cut to the buffer's bits. 32-bit Z keeps 8 bits of the fraction.

If two vertices are equally high, the top one is the first of them and the bottom one the last, in the order of the setup
engine's three slots. Lists fill them in order. In a fan, a new vertex replaces the older of the last two, so in every
other triangle those are swapped. Strips aren't known.

Neither the order of the vertices nor moving a triangle by whole pixels changes anything else. Two different triangles on one
plane can be a step apart, though, unless its slopes are round numbers.

**Other values:** colours, specular colour, fog and Z are linear on the screen; only texture coordinates follow the perspective.

### How colours are interpolated **[H]**

From pcipoke `rage128_3d_interp.py` (run 20261228-121444), which reads the interpolators back after single triangles. These
rules give every step of 417 triangles, every value read from 207 of them, and every pixel of 64 pictures. They're the same for red, green, blue, alpha,
specular colour and the fog factor.

1. The vertices' colours are whole levels, 0 to 255.
2. The steps are worked out as for Z, with the same `s` and sides times `s`. The four products are cut towards zero to whole
   multiples of 1/4096 level. The difference counts modulo 8192 levels.
3. The way from the vertex to a pixel's centre is counted in sixteenths of a pixel, *n*. From the top vertex to the first
   centre on or below it, *n* is 0 to 15. Along the row it's the same, in the direction the row is drawn: from the edge between
   the top and the bottom vertex to the middle one. Going left with a vertex right above or below a centre, *n* is 16 instead of
   0, unless that edge goes left.
4. That part of a step is `(step >> 2)·(n >> 2) + (step >> 4)·(n & 3)`, with the step's sign for the direction and the shifts
   cutting downwards. The one down and the one across are added separately. From there on whole steps are added.
5. The level is the value without its fraction, modulo 512: 0–255 as it is, 256–383 gives 255 and 384–511 gives 0.

### How texture coordinates are interpolated **[H]**

From pcipoke `rage128_3d_interp.py`, runs 20261228-123144, -123205 and -124119. No readable register shows these, so they were
read through a 1024x1024 texture whose texels hold their place, with coordinates so large that every bit shows. The rules give
the texel of all 157,000 pixels tried, with coordinates below 2^24 texels. With them, a frame of Chess drawn by the
emulation is the same as the card's in every pixel.

1. *S·Q*, *T·Q* and *Q* are interpolated, each on its own. The setup engine multiplies S and T by Q, unless
   TEXTURE_ST_DIRECT says that they come multiplied.
2. Each gets the power of two just above the largest of its three vertices' values. The vertices are cut to 24 bits below that.
3. The steps are worked out as for colours, with 27 bits. So is the way to the first pixel's centre, but bit by bit: for each
   bit of *n*, `(step · bit) >> 4`. The step across has the sign described under Z, and is subtracted if the row is drawn
   against that edge's direction.
4. *Q* is scaled to have a leading 1. The next 8 bits pick an entry in a table and the 10 after them are a place *p* on the
   line to the next entry: `1/Q = (value · 1024 + 512 − (entry & 1) − fall · p) >> 10`, in 2^-18. In even entries *p* is at
   least 1. The rest of Q is dropped. The table is in [reciprocal.csv](reciprocal.csv). 1/Q for a Q of 1 is 1 − 2^-18.
5. *S·Q* is cut to 18 bits, multiplied by 1/Q and cut to 18 bits again. Negative values have all their bits inverted before the
   multiplication and after it.

What a *Q* of 0 or less does isn't known.

### The setup engine's registers **[H]**

They keep the last triangle's values and can be read. Nothing is known to write them, but for Mac OS X's OpenGL and Windows XP's
GDI, which use 0x1A40–0x1A9C for gradients.

| Address         | Content                                                                                                 |
|-----------------|---------------------------------------------------------------------------------------------------------|
| 0x1A40–0x1A9C   | Steps across and down and value of each colour channel, 12 bits of fraction above 4 unused ones         |
| 0x1AA0 / 0x1AA4 | Z's step across, high and low dword, in units of 2^-59 (the low 15 bits read 0)                         |
| 0x1AA8 / 0x1AAC | Z's step down                                                                                           |
| 0x1AB0 / 0x1AB4 | Z's value, the same units (the low 27 bits read 0)                                                      |
| 0x1B00          | First vertex: S (float)                                                                                 |
| 0x1B04          | T                                                                                                       |
| 0x1B08          | RHW                                                                                                     |
| 0x1B0C          | Specular colour, with the fog factor in the top byte                                                    |
| 0x1B10          | Z (float)                                                                                               |
| 0x1B14          | Colour, ARGB                                                                                            |
| 0x1B18          | X in bits 31:16 and Y in 15:0, in sixteenths of a pixel                                                 |
| 0x1B1C          | The triangle's area, twice over (float)                                                                 |
| 0x1B20–0x1B3C   | Second vertex                                                                                           |
| 0x1B40–0x1B5C   | Third vertex                                                                                            |
| 0x1B60–0x1B68   | The three vertices' second RHW                                                                          |
| 0x1B6C–0x1BC0   | The same vertices again by field: S, T and RHW of each, specular colours, Z, colours, X and Y, the area |
| 0x1BE8–0x1BFC   | S2 and T2 of the three vertices                                                                         |

A step across has its sign changed if the edge from the top to the bottom vertex goes left. The values are those of the last row
drawn, at the pixel beside that edge.

## Timing **[H]**

Measured with pcipoke (`rage128_3d_time.py`) on a Mac Rage 128 GL PCI with 16 MB, engine at 89.9 MHz and memory at
100 MHz as its Open Firmware sets them, 128 bits wide. The display showed 640x480 at 8 bpp meanwhile.

**The engine draws two pixels a clock**, 180 Mpixels/s, whatever the shading, and with fog, specular colour,
dithering or the alpha mask on: they cost nothing. Slower are, in Mpixels/s for 640x480 rectangles:

| What                                                             | 16 bpp, Z16 | 32 bpp, Z24 |
|------------------------------------------------------------------|-------------|-------------|
| No Z, no texture                                                 | 180         | 180         |
| Z test and write                                                 | 169         | 92          |
| Z test, no write                                                 | 180         | 152         |
| Z test that fails                                                | 180         | 156         |
| Blending with source alpha factors                               | 179         | 128         |
| Blending with colour factors (dst, src and one, 1 - src)         | 90          | 90          |
| 1555 texture, nearest                                            | 178         |             |
| 1555 texture, linear, one texel a pixel                          | 103         | 103         |
| the same, 0.1 / 0.5 / 2 / 4 / 8 texels a pixel                   | 138 / 103 / 160 / 79 / 36 |  |
| 8888 texture, linear                                             | 64          | 62          |
| Trilinear, 1555                                                  | 61          |             |
| Two 1555 textures, linear                                        | 38          |             |
| Z16 write, 1555 texture, linear (Nanosaur, most of Unreal)       | 102         | 83          |
| the same with colour factors in the blending (Unreal's light maps) | 76        |             |

- **Pixels that fail the Z test take as long as those that are drawn**, texture and all.
- Colour factors need a clock for every pixel instead of every two.
- Tiled and linear textures and Z buffers hardly differ.

**2D**, 640x480 (more in "Timing" in [2d-engine.md](2d-engine.md)): clears 717 Mpixels/s at 16 bpp and 360 at 32 (1.44 GB/s), a quarter less into a tiled surface; copies
336 and 169; the scaler 180, whether doubling or not, and 144 to 160 with its filter.

**Triangles:** at least 30 clocks each (0.33 us) solid, 36 Gouraud, 67 (0.74 us) with texture, Z and fog, at 11 dwords a
vertex in a strip. Above that the pixels count, and one to two clocks more for every row, so tall thin triangles are slow: 2x32 pixels takes 77 to 89
clocks.

**Whole pictures** add up from these. A copy to the screen, a Z clear and a colour clear were measured at 61 lines of 31.8 us and come to 60.7 from the
table. Unreal's pictures of about 1 Mpixel took the card 10 to 27 ms, Nanosaur's 3 to 9 ms. For what the bus adds, see "Pictures the card fetches itself" below.

**State changes**, with the packets Mac OS 9 sends, between textured triangles of 128 pixels (good to about 0.5 us):

| Before each triangle                                            | Added, us | Engine clocks |
|-----------------------------------------------------------------|-----------|---------------|
| TEX_CNTL_C, as before every draw                                | 0.8 - 0.9 | 70 - 80       |
| A change of texture or mode: 23 registers, purge, wait for idle | 2.6       | 230           |
| the same without the purge and the wait                         | 1.8       | 165           |

- The texture cache flush in TEX_CNTL_C costs nothing that shows; the write itself does.

**Lines and points:** at least 30 clocks a line (0.33 us), else 3 to 4.5 a pixel. With source alpha blending
7 to 9 a pixel, and 19 if the line is level. A point takes 20 to 30.

- Unreal makes 300 to 400 such changes a picture, so about 1 ms.

### Pictures the card fetches itself

The times above are for packets sent by PIO. In a Mac the card fetches them from memory, in indirect buffers. Measured that way with pcipoke
(`rage128_3d_dma_time.py`), on a 33 MHz PCI bus, with whole pictures captured from games in MAME and cut into the same buffers as the driver's:

| Picture, 640x480                 | Uploads, KB | Whole, ms | Without uploads, ms |
|----------------------------------|-------------|-----------|---------------------|
| Unreal, passage in Rrajigar Mine | 513         | 21.9      | 15.4                |
| Unreal, with a pickup message    | 384         | 15.3      | 10.4                |
| Unreal, NyLeve's Falls           | 327         | 16.3      | 12.3                |
| Unreal, flyby                    | 224         | 27.4      | 24.7                |
| Unreal, Vortex Rikers            | 10          | 13.2      | 13.2                |
| Nanosaur, five pictures          | 0           | 3.1 - 9.3 |                     |

- **Texture uploads (HOSTDATA_BLT) stop the engine** until their data is there, so their time is added to the picture's. They go at about 80 MB/s, as fast as the bus does with
  nothing else to do. That is 4.5 engine clocks a dword, against a quarter of a clock for drawing them.
- **Everything else arrives while the engine draws** and adds nothing in these pictures: state and vertices don't wait for the bus.
- **Vertices aren't added to the drawing. They set the least a triangle takes**, which only shows in small ones. For textured triangles that's 6 clocks a dword of new vertices by PIO
  (the 67 clocks above are 11 dwords), and about 3 when fetched. The 3 is a fit to five Nanosaur pictures, not a direct measurement.
- An emulator that charges uploads by their pixels alone is 20% short on the first three pictures. One that adds the vertices' time to the drawing makes Nanosaur 20 to 50% too slow.
- AGP cards weren't measured.

The Apple card can't run at 66 MHz (its PCI status says so, see [pci-and-apertures.md](pci-and-apertures.md)), so it should get no more than this in the 66 MHz slot of a Power Mac G3
(Blue & White) or G4 "Yikes!" either **[A]**.

## Performance reference **[H]**

Unreal's own frame counter on a Power Mac G4 "Yikes!" **overclocked to 450 MHz** (they shipped at 350 and 400), with the Apple OEM Rage 128 GL,
Mac OS 9, RAVE renderer, DisableVSync on:

| Scene                             | Resolution                 | Frames per second |
|-----------------------------------|----------------------------|-------------------|
| Timedemo, average                 | 320×240 doubled to 640×480 | 56–58             |
| Looking at the sky                | 640×480                    | about 40          |
| Passage in Rrajigar Mine, average | 640×480                    | 40                |

The passage is the one between the start of the map (Dig.unr) and the forcefield control area.

These include the CPU's share, so they are no measure of the card alone; for that see
"Timing" above. At the sky it is the card that limits: that picture alone takes it 23 ms.

**Don't tune the card's timing to these.** With the times above, MAME's 400 MHz G4 gets 50 in the passage and 72 in the timedemo. The likely reason is that its CPU
pays nothing for memory, cache misses above all **[A]**.

## Things that look wrong but match real hardware **[H]**

Don't chase these.

### Unreal, Mac OS 9, RAVE renderer

Unreal's RAVE renderer is buggy and causes problems on real hardware. These
issues should happen both on the retail release and when the game is patched
to version 224.

- Fog effects are missing. Obvious examples are: moat in the intro flyby,
  ventilation shafts in Vortex Rikers, crossroads/mining area in Depths of
  Rrajigar, final teleporter in Outpost 3J, Illumination mothership generator
  explosion, various areas in The Darkening.
- Incorrect alpha rendering: leaves on trees in NyLeve's Falls have a black outline.
- Bright dashed lines where walls meet, for example in Rrajigar Mine, and dots in NyLeve's Falls' sky. Explained below.
- Saw-toothed edges where boxes stand on the floor (DmDeck16), and distant buildings showing through rock (The Sunspire). Explained below.
- An enemy's weapon isn't held right in The Sunspire: turned the wrong way, or floating beside the enemy. Explained below.

Under MAME, distant trees there have solid black around the leaves. That comes from
the game or the driver, not from the drawing: near trees use a 256x256 1555 texture whose
clear texels have alpha 0, drawn with TEX_CNTL_C bit 13; distant ones a 128x128 copy
where the same texels are opaque black (0x8000), drawn without it **[D]**. A card draws
both the same way from the same packets **[H]**. Which version a tree gets changes from run
to run: near trees are often black too. Perhaps it's decided by what first uses
the texture, the trunk or the leaves.

**HUD messages** ("You picked up...") fade out or fade to black depending on **HighDetailActors** in the renderer's settings. When they
fade to black, the driver sends darker and darker vertex colours with alpha at 1 and alpha blending, which can't end in anything else **[D]**. Compare the settings before suspecting the
blending.

**The dashed lines and dots** are pixels that get a light map more than once. Ten captures of Rrajigar Mine, played back on a card, show the same
ones as MAME, and all 3,072,000 Z values are the same **[H]**. There are two causes:

- **Slivers:** corners are cut to quarter pixels, which can turn a very thin triangle over. It then overlaps its neighbours, and each of them
  lights the shared pixels. Which pixels depends on the exact view, so these come and go.
- **Masked surfaces flush with a wall:** where the texels are clear nothing is drawn, so the wall's Z stays. The light map then draws where Z is equal.
  Along the edge that touches the wall, the two agree in 16 bits on some rows, and the wall is lit a second time.

**The saw-toothed edges and the buildings showing through** come from too coarse a Z. The game sends Z = 1 − 1/*d* for a distance *d* **[D]**, so with
16-bit Z one step covers about *d*²/65536 units:

| Scene    | Distance | One step of Z16 | Different Z values in the picture |
|----------|----------|-----------------|-----------------------------------|
| DmDeck16 | 1200     | 22 units        | 76                                |
| Spire    | 9000     | 1200 units      | 8                                 |

Surfaces that share a step pass the Z test (<=) in the order they're drawn, so the later one shows. The game draws walls and floors texture by texture,
and that order isn't always the same: with the boxes first and the floor second the edges are saw-toothed, and in another capture from nearly the same
place, also with 16-bit Z, the floor comes first and they're clean **[D]**. So seeing them right once, on any machine, doesn't mean much.

The card draws both faults from the same packets, and
all 921,600 Z values in three captures are the same as MAME's **[H]** (pcipoke `rage128_scenes.py`, run 20261231-155012). The buildings have also been seen
in the game on a real Mac. Drawn with
24-bit Z by the emulation, and nothing else changed, both are gone. Not known: whether the game or the driver chooses 16 bits. It
may not depend on the monitor's number of colours: Nanosaur, also a RAVE program, switches to 640x480 in colour even from black and white.

**The loose weapon** has been seen on a real Mac too, so it's neither the renderer nor the emulated CPU. The game sends its vertices that way: in three
of five captures from MAME the weapon is about 60 units from an enemy 85 units tall, and between some of them it turns by over 100° while the enemy
turns by about 5°. Its shape and size stay right **[D]**. Whether other renderers have it hasn't been checked.

Additionally, this port has these issues that occur on all renderers:

- Glitching/misshaped polygons: as the camera turns past the castle tower in the
  flyby, a large mis-shaded polygon appears to the right of the screen, and, to the
  right of that, there will be another polygon with a glitching texture. Affects
  RAVE, Glide and the software renderer.

Known non-renderer bugs that happen under MAME but not on real hardware:

- Lockup in Illumination (ExtremeDGen.unr): Run forward to the alcove and look back
  at the core explosion. Once the core disintegrates (marked by the "veeeee" spawning
  sound), the emulated Mac in MAME will suffer by dropping a lot of frames or locking
  up entirely. This does not happen on the Yikes.
