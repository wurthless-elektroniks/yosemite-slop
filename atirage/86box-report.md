# RAGE II family: two real cards against 86Box (master d676a6aac, 2026-12-22)

Follow-up to 86Box issue #9951, after bb969a309 ("model the Rage II+DVD's measured 3D and field behaviour"). Measured on two PCI cards:

- **RAGE II+DVD**, 1002:4755 revision 0x9A, 4 MB SGRAM;
- **RAGE IIC**, 1002:4756 revision 0x7A.

It covers `mach64_rage2_family()` only. **The Rage Pro was not measured**: where the two share code in 86Box, nothing here says the Pro should change.

## Results

The recorded tests were replayed through 86Box's own engine, as it is and with the rules below added. "Same" is byte for byte:

| Cases                                                  | Count | Same, 86Box now | Same, with the rules | The rest                                                        |
|--------------------------------------------------------|-------|-----------------|----------------------|-----------------------------------------------------------------|
| A driver's register streams (2D and 3D, 16 and 32 bpp) | 2,560 | 126             | 2,532                | 14 without a valid palette, 14 where the card varies or gave up |
| Mip maps, filters, light functions                     | 49    | 3               | 43                   | 6 that read memory past the texture (unknown to the replay)     |
| Maps past their short side, with known memory          | 11    | 0               | 11                   |                                                                 |
| Colour compare, mixes, lines, CL8 and YUV scaling      | 170   | 66              | 169                  | 1 without DAC_CNTL bit 11, an arbitrary colour on the card      |
| Front-end scaler                                       | 90    | 7               | 88                   | a source width of 0, and diffusion at 32 bpp                    |

The register streams come from a Mac OS driver, replayed on the cards from a PC. They are only a large set of register writes with known results; apart from how much the diffusion dither matters,
nothing below is specific to the Mac. Three rules were measured on the cards but not tried in 86Box: TEX_PALETTE's DAC_CNTL bits, the IIC's source factors 6 and 7, and the registers a line leaves.

## Both cards

### Scissors, coordinates and TouchMaster II

**Horizontal scissors are 13 bits, signed, on both cards.** 86Box has that for the II+ but gives the IIC 14 bits, because Midway TouchMaster II writes SC_LEFT_RIGHT = 0x1FFF3FFF and draws everything
through the front-end scaler. In 13 bits that is left −1, right −1. A 16 × 16 rectangle at (0, 0) with that value:

| Engine           | RAGE IIC (4756h rev 0x7A) | RAGE II+DVD (4755h rev 0x9A) | 86Box, IIC |
|------------------|---------------------------|------------------------------|------------|
| 2D fill          | nothing                   | nothing                      | drawn      |
| 3D trapezoid     | nothing                   | nothing                      | drawn      |
| Front-end scaler | nothing                   | nothing                      | drawn      |

- SC_LEFT and SC_RIGHT are 13 bits, signed; SC_TOP and SC_BOTTOM 15. SC_RIGHT 0x0FFF is open, 0x1000 is −4096, 0x1FFF is −1, and 0x2000 is 0 (bits above the
  field are ignored).
- 14 bits also break the other way: 0x0FFF1000, fully open on the real chip (−4096 to 4095), draws nothing on 86Box's IIC (4096 to 4095).
- **So the game can't have shown anything on a chip like these.** 86Box's comments point at two chips: the game's kernel attaches only to 4756h, but its diagnostics accept only
  4742h, and its `dl.r2c` is built with `-DRAGEPROAGP`. A Rage Pro would explain the value if its scissors are 14 bits wide, as ATI's RAGE LT PRO guide
  has them. That is a guess: no Rage Pro was measured.
- **Not measured**: the AGP IICs (4757h, 4759h, 475Ah), IIC revision 0x3A, any Rage Pro, and what DP_SET_GUI_ENGINE leaves in the scissors on either card.
- What would settle it: which ATI chip is on a real TouchMaster II board, or the same test on a Rage Pro.

If the game has to keep running on the IIC, that looks like a case for an explicit exception, not for the chip's normal behaviour.

**The other rules behind `mach64_rage2plus()` hold for the IIC as well**: drawing at negative X and Y and past the pitch, the scaler's 15-bit height,
GUI_STAT's scissor flags at bits 11:8, packed registers reading 0, accumulators that ignore writes at SCALE_3D_FCN 0, and DST_BRES_LNTH setting DST_WIDTH and DST_HEIGHT.

### Textures and lighting

T(x, f) is the blender's product, which 86Box has as `mach64_3d_rage2_product()`. Its table can go: with F = f + 1, ((x (F >> 4) >> 3) + (x (F & 15) >> 7)) >> 1 gives the same for all 65,536 pairs. The filter and the blend between two levels share one rounding:

    between(p, q, f, n) = (((p * (n - f)) >> k) + ((q * f) >> k) + 1) >> 1        k = 2 for n = 8, k = 3 for n = 16

**Filter and levels**

| What                                          | The cards                                                                                         | 86Box                                                               |
|-----------------------------------------------|---------------------------------------------------------------------------------------------------|---------------------------------------------------------------------|
| Bilinear                                      | `between()` in eighths, down first, then across                                                   | across, then down, exact and rounded                                |
| TEX_BLEND_FCN 1                               | `between()` of the two levels in sixteenths, weight 2k − 1 in eighth k of the octave              | the same weight, exact and rounded                                  |
| FCN 1: alpha and mask bit                     | level L + 1's while its weight is above 0                                                         | alpha blended; the mask bit is level L's                            |
| Alpha of a filtered texel                     | not filtered: the point-sampled texel's                                                           | filtered                                                            |
| FCN 2 or 3 without BILINEAR_TEX_EN, magnified | nothing drawn                                                                                     | FCN 2 is point sampled                                              |
| FCN 3: alpha                                  | the level's weight, whatever TEX_MAP_AEN and the mask say; 0 while magnified or with mip maps off | the weight only with alpha blending on; the texel's while magnified |

**TEX_LIGHT_FCN.** t is the texel, i the interpolated colour, ta and ia their alphas:

| Function   | The cards, TEX_MAP_AEN set          | The cards, clear | 86Box                       |
|------------|-------------------------------------|------------------|-----------------------------|
| 1 modulate | T(t, i)                             | T(t, i)          | t × i / 255                 |
| 2 decal    | min(255, T(t, ta) + T(i, 255 − ta)) | T(t, ia)         | an exact lerp in both cases |
| 3          | T(t, ta)                            | T(t, ia)         | t                           |

- The alpha that goes on to the blender and to function 3 is ta only with TEX_MAP_AEN set *and* TEX_AMASK_AEN clear, else ia; decal always passes ia on. Under TEX_BLEND_FCN 3 it is the weight, and
  decal without TEX_MAP_AEN uses the weight too.

**Stepping S and T.** The dropped low 5 bits make the order of the steps visible:

- Between rows, when the span is filled in the direction the leading edge steps, the edge's X steps come first and the Y step after them; when it is filled the other way, the
  Y step comes first. 86Box always takes the Y step first.
- A span filled against the edge's direction steps by X_INC2 − XINC − 1 (a NOT, not a negation), then by X_INC2 more at every pixel. 86Box walks the forward steps backwards.
- The mip level's "step to the next row" follows the span too: it changes by ±(XY_INC2 without its low 7 bits) at every pixel, the first one included when filling against the edge.
  86Box keeps the row's value.

The first two matter: leaving out either one drops the matching streams from 2,532 to about 1,890.

**A map past its short side** (64 × 16 at level 5 and up). The 4-bit exponent log2(side) − level goes negative and into a decoder that is right only for 0 to 10: 15 gives a row pitch of
(v << 7 | v << 9 | v << 10) and 14 gives (v << 6 | v << 10), and the coordinate's mask follows the lowest shift. 86Box stops at a side of 1. Rare in practice.

**TEX_PALETTE** is ignored unless DAC_CNTL bits 10 and 11 are both set, and keeps all 8 bits of each colour with the DAC in 6-bit mode; 86Box always takes it and keeps 6.

### Colour compare and DP_MIX

CLR_CMP_CNTL 2:0 is a full 3-bit field, and the pixel is dropped when:

| Function | The cards                                        | 86Box    |
|----------|--------------------------------------------------|----------|
| 0        | never                                            | the same |
| 1, 3     | always                                           | 3 never  |
| 2        | never; always if the value compared is the texel | never    |
| 4, 6     | not equal                                        | 6 never  |
| 5, 7     | equal                                            | 7 never  |

- **Source 1** (the pixel about to be written, after blending and dithering but before DP_MIX) works in 3D as well; 86Box's 3D engine ignores it.
- **Source 2, the texel**: compared as 8:8:8 after widening, with an alpha of 255. That goes for ARGB1555, RGB565 and ARGB4444, and a CL8 texel is its *palette colour*. 86Box compares
  the raw 16 bits or the index. Its comment gives a reason (Forsaken keys with a mask of 0xFFFF), and that may well be right for the Rage Pro, so please check which chip that was before changing the shared code.
- In the 2D engine sources 2 and 3 never drop anything (86Box looks at bit 24 only), and at 16 bpp only the low 16 bits of colour and mask count.
- **DP_MIX applies to 3D pixels**, after the dither and before DP_WRITE_MASK. 86Box's 3D engine writes the source whatever the mix is.

### 3D lines

- DST_CNTL bit 16 (BRES_SIGN_AUTO) isn't kept on these chips: only DST_BRES_SIGN breaks the tie of a zero error.
- If the error is still positive after DEC (or 0 with DST_BRES_SIGN clear), DEC is added a second time in place of INC. Ordinary lines never get there.
- Afterwards DST_BRES_ERR and the interpolators also hold their values at the last pixel. 86Box moves DST_X and DST_Y only.

### Front-end scaler

- **A scaled pixel ends like a 3D one**: the alpha bit or byte is written 0, blending uses T (86Box uses the general blend here), fog works, and Z_CNTL's test and writes apply with Z_START
  and its increments. The alpha alone accounts for 49 of the 83 scaler cases that differ now.
- **Rounding**: `between()` in sixteenths, down first, then across.
- **TEX_MAP_AEN's alpha is the wrong pixel's**: the source pixel to the right of the one drawn, unfiltered; when filtering, also one down unless the weight down is 0.
- The alpha mask looks at the source pixel closest to the position (a weight of 8/16 and up goes to the next one), as colour compare does with NEAREST_TEX_VIS. 86Box's mask takes
  the one rounded down.
- **The accumulators** are a source pixel plus a signed 21-bit remainder: the source pixel only advances while the remainder isn't negative. That gives 86Box's positions up to increments of just under
  16; from 16 on the walk stops now and then. Below 0 the first pixel repeats, neighbour included.
- A source height of 0 acts as 1.
- SCALE_VACC afterwards holds the last row's fraction, plus 1.0 if the last step reached a new source row, not the start plus height × increment.
- **YUV 4:2:2, byte order**: format 11 is U, Y0, V, Y1 in memory (UYVY) on both cards. 86Box has Y0, U, Y1, V, which is what ATI's name for it, VYUY, suggests. The same upload path gives every RGB
  format the right way round.
- **YUV to RGB** (format 11): with y = Y clamped to 16..235, less 16, and u, v = U, V clamped to 16..240, less 128, every product rounded down:

      L = 9 y >> 3
      R = L + (25 v >> 3),   G = L - (25 u >> 6) - (13 v >> 4),   B = L + 2 u        each clamped to 0..255

  The chroma isn't placed by SCALE_UV_HACC: that only gives the pace and the fraction for a two-entry shift register fed from the luma's position. Set up as a driver does (half the luma's
  start and increment) it is the pair you'd expect.
- **Format 12** has format 11's byte order too, but repeats the source's first row for the whole rectangle, on both cards. What it's for is unknown. 86Box has it as Y0, V, Y1, U.
- YUV *destinations* were not measured.

The exact chroma walk, and how compare and mask treat a YUV source, are in [rage2dvd-hardware.md](rage2dvd-hardware.md), "The front-end scaler".

### Diffusion dither

With DITHER_EN set and SCALE_DITHER clear, the 4-bit carry of each channel **never restarts** by itself. It runs on from span to span, trapezoid to trapezoid, through lines and scaled rows. Every
pixel walked adds to it, drawn or not: scissored, failing Z, killed by the mask. Only DITHER_INIT restarts it, at every span (every pixel of a line). With dithering off it moves by the plain
value's low bits, and the ordered dither leaves the table's rank in it.

- In the streams this is by far the largest difference: 80 million channel values, all one step off. On its own it takes the matching cases from 126 to 1,805.
- **For Windows software it probably matters little.** ATI's Windows ATI3DCIF.DLL sets SCALE_DITHER by default, the ordered table, which 86Box has right. The Mac driver uses this mode for nearly everything.
- It costs something: pixels cut by the scissor must still be coloured, and rows can no longer be shared between threads in this mode (`mach64_3d_rows_shared()` allows it now because of the restart).
  Since the error is never more than one step, leaving it as it is with a corrected comment would be reasonable.

### What 86Box has right

Edge walks with their 18-bit wrap and crossed rows (12 of 13 cases; the other is the dither's), Z's values and test in 3D, colour and Z saturation, the blend product, the ordered dither at 555 and 565, the 9/8 level rule, the 3-bit bilinear fraction,
CL8 through the DAC palette, the scaler's RGB formats, positions and edges.

## RAGE II+DVD only

- ALPHA_BLEND_SRC and ALPHA_BLEND_DST codes 6 and 7 are both bitwise: alpha OR the other colour, 255 less (alpha AND it). 86Box has this.
- CL8 textures drawn without DAC_CNTL bit 11 show one arbitrary palette entry that changes from boot to boot. Nothing to model.
- 48 FIFO entries. 86Box has this.
- **16 PLL registers**: indexes 0x10 to 0x1F read back 0x00 to 0x0F. 86Box keeps them as registers of their own.
- One clock for engine and memory, 66.8 MHz after the BIOS's set-up.
- Two faults of the card, not worth emulating: a few texels of minified bilinear textures are misread, and registers written while a 2D fill runs can hang the engine.

## RAGE IIC only

- **ALPHA_BLEND_SRC codes 6 and 7 act as 4 and 5**: source alpha, 255 less source alpha. As destination factors they are bitwise, as on the II+DVD. 86Box has them bitwise in both places.
- CL8 textures drawn without DAC_CNTL bit 11 show palette entry 0.
- 128 FIFO entries. 86Box has this.
- **A second PLL, SCLK, can clock the engine apart from the memory.** SCLK_FB_DIV is PLL 0x15, SPLL_CNTL1 0x16 and SPLL_CNTL2, with the post divider, 0x17. PLL_GEN_CNTL (0x03) bits 6:4 = 6 select it for the
  engine; the memory stays on MCLK_FB_DIV. The card's BIOS runs the engine at 74.8 MHz (0x15 = 0xA2, 0x17 = 0x10, 0x03 = 0x64) and the memory at 83.1 MHz. Measured by timing trapezoids: the engine is 1.120 times
  as fast as the II+DVD's, as SCLK gives; the memory clock would give 1.244. 86Box keeps the registers but has no engine clock, so nothing there is wrong.

## Corrections to #9951

| #9951 said                                                | It is                                                                                              |
|-----------------------------------------------------------|----------------------------------------------------------------------------------------------------|
| The dither carry starts at 0 at each span's lead pixel    | It never restarts by itself; see "Diffusion dither"                                                |
| DITHER_INIT has no effect                                 | It is what restarts the carry at every span                                                        |
| TEX_BLEND_FCN 2 alone point samples a magnified pixel     | Nothing is drawn, as with FCN 3                                                                    |
| Texel addressing matches the card                         | Not past a map's short side; see "Textures and lighting"                                           |
| Edge walk and its ties match the card                     | Trapezoids do; 3D lines have exceptions, see "3D lines"                                            |
| S/T steps drop the increment's low 5 bits                 | Right but incomplete: the order of the steps and the direction of the span matter too              |
| The alpha mask uses the point-sampled texel's bit         | Right, but with TEX_BLEND_FCN 1 it is the next level's texel while that level has any weight       |
| CL8 without DAC_CNTL bit 11 draws one fixed entry         | Not fixed: on the II+DVD it changes from boot to boot, on the IIC it was entry 0. Nothing to model |
| T(x, f) is only available as a table                      | It has a formula, see "Textures and lighting"                                                      |
| Factor codes 6 and 7 are bitwise                          | On the II+DVD. On the IIC the source factors 6 and 7 act as 4 and 5                                |
| Colours 0x100..0x12C draw 255, the turn to 0 not measured | Measured: it is at 0x180, halfway, and the same for Z. That is what 86Box assumed                  |

The rest of #9951 stands, for both cards.

## Checking it

- [rage2dvd-86box-scripts/analysis-card-rules.patch](rage2dvd-86box-scripts/analysis-card-rules.patch) puts the rules (but the three named under Results) into d676a6aac behind switches (`CARD=0xffffffff`; one bit a rule). It was written to test the
  rules, not as code to merge, but `card_rules.h` states each of them exactly.
- [86box-patches/mach64-macrun-tests.patch](86box-patches/mach64-macrun-tests.patch) is the 2,560-stream suite. Its data file is too large for the repository; it can be provided.
- Everything measured on the cards: [rage2dvd-hardware.md](rage2dvd-hardware.md) and [rage2c-pci-hardware.md](rage2c-pci-hardware.md). The comparison's history: [rage2dvd-86box.md](rage2dvd-86box.md).
