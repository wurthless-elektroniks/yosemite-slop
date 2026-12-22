# The RAGE II family's real cards vs 86Box's mach64 3D (2026-12-10 to 2026-12-22)

The macrun RAGE IIC streams that ran on the real RAGE II+DVD (pcipoke run 20261210-135737, see
[rage2dvd-hardware.md](rage2dvd-hardware.md)) replayed through 86Box's Rage II+ draw engine, and the
surfaces compared with what the card drew. Also: what the comparison taught about the RAGE II's
dithering, and how to do this kind of analysis again.

Tags: **[H]** the card (run 20261210-135737; the field-width runs in "Field widths"; run 20261216-100748
for the 2026-12-16 dither sections; run 20261216-101734 in "Alpha writes"; run 20261216-103847 in
"Blending and fog"; run 20261216-142008 in "Z values";
runs 20261216-143152 to -151005 in "Texturing"); **[86]** 86Box
master at fc2e44d1c (9dde9d77c in "Leads followed", ed0ff7fb6 in "Field widths", "3D registers" and "Trapezoid walk", a8b3f3d19 in "86Box master a8b3f3d"), its mach64 3D engine (`vid_ati_mach64_3d.c`) unchanged unless stated; **[A]** analysis of the card's pixels against 86Box's
pre-dither colour for the same pixel (scripts below); **[?]** unconfirmed.

**Start with the next section**: it is the current state. The sections after it are the record, each against the 86Box master it names; much of what they list has
gone into 86Box since. What to tell 86Box's developers is written up on its own in [86box-report.md](86box-report.md), with every rule and what 86Box does instead.

## Where 86Box stands: master d676a6aac (2026-12-22) [H] [86]

Its 3D engine and scaler are the same as in a8b3f3d19 (only the overlay and the border colours changed), and the 2,560 macrun streams draw the same surfaces to the byte. New here:
every suite that keeps its register writes was replayed through 86Box's engine, on both chips, and every rule in [rage2dvd-hardware.md](rage2dvd-hardware.md) was put into it behind a switch (except
TEX_PALETTE's DAC_CNTL bits, the IIC's source factors 6 and 7, and the registers a line leaves)
([analysis-card-rules.patch](rage2dvd-86box-scripts/analysis-card-rules.patch)). "Exact" is byte for byte, Z included:

| Cases                                                        | Runs                       | Count | Exact now | With the rules | What is left                                                                     |
|--------------------------------------------------------------|----------------------------|-------|-----------|----------------|----------------------------------------------------------------------------------|
| macrun streams                                               | 20261210-135737            | 2,560 | 126       | 2,532          | 14 CL8 (palette artefact), 10 geom and 2 snap (slips), 2 the replay gave up on   |
| mip maps, filters, light (`rage2_trilinear`)                 | 20261221-150805            | 49    | 3         | 43             | 6 short-sided maps that read memory the run didn't save                          |
| short-sided maps, the memory known (`rage2_trilinear_shape`) | 20261221-155358            | 11    | 0         | 11             |                                                                                  |
| crossed rows (`rage2_crossed`)                               | 20261221-160343            | 13    | 12        | 13             |                                                                                  |
| colour compare, mixes, lines, CL8, YUV                       | 20261222-105853, -110840   | 170   | 66        | 169            | CL8 without DAC_CNTL bit 11                                                      |
| front-end scaler                                             | 20261222-092943            | 90    | 7         | 88             | a source width of 0; diffusion at ARGB8888                                       |
| four pictures from Mac OS programs (`rage2_scenes`)          | 20261222-115336            | 4     | 2         | 4              |                                                                                  |

The counts are the RAGE IIC's where a run has both cards; the II+DVD gives the same ones, except 39 instead of 43 in `rage2_trilinear`, where four cases have one to four pixels of its
flaky fetch.

With the switches off the patched engine draws what 86Box draws, everywhere. So the rules account for every difference, and the macrun cases left are the ones no renderer gets
(rage2dvd-hardware.md, "The rules against the macrun streams").

**What each rule is worth**: all of them on but one.

| Rule left out                                                 | Exact of 2,560 macrun | Also shows in                                              |
|---------------------------------------------------------------|-----------------------|------------------------------------------------------------|
| the diffusion carry runs on (86Box: starts again every span)  | 129                   | lines, diffused scaling                                    |
| a span against the edge steps by a NOT                        | 1,890                 |                                                            |
| the order of the lead's and the row's S/T steps               | 1,891                 |                                                            |
| TEX_LIGHT_FCN by T, unfiltered alpha                          | 2,147                 | 9 of the 43 light and filter cases                         |
| rounding of the filter and of the blend between levels        | 2,385                 | 31 of the 43, 8 of compare                                 |
| the mip level's step down follows the span                    | 2,522                 |                                                            |
| TEX_BLEND_FCN 1 to 3 (alpha, mask, FCN 2 alone)               | 2,532                 | 21 of the 43                                               |
| maps past their short side                                    | 2,532                 | all 11                                                     |
| colour compare                                                | 2,532                 | 36 of 162                                                  |
| DP_MIX on 3D pixels                                           | 2,532                 | all 8 of its cases                                         |
| a scaled pixel's end: alpha 0, T, fog                         | 2,532                 | 79 of the 88 scaler cases (49 of them only by their alpha) |

The carry on its own takes 126 to 1,805. It is the largest number and the least urgent for 86Box: ATI's Windows ATI3DCIF.DLL uses the ordered dither by default
(SCALE_3D_CNTL 0x020002CF, [rage-pro-3d-registers.md](rage-pro-3d-registers.md)), which 86Box has right.

**Two findings of ours that 86Box took over were wrong**, both corrected here since: the carry's restart, and TEX_BLEND_FCN 2 without BILINEAR_TEX_EN while magnified, which draws nothing (the
table in "Texturing" said point sampled).

**The IIC.** 86Box leaves its fields as they were before bb969a309: 14-bit horizontal scissors, for TouchMaster II, and with them none of the II+'s other field behaviour. The PCI IIC measures like the II+DVD in all
of it. In 86Box's IIC 0x1FFF3FFF draws and 0x0FFF1000, the open scissor in 13 bits, doesn't, in the 2D engine, the 3D engine and the scaler alike; on the card it's the other way round. Its
source factors 6 and 7 are the II+DVD's; the IIC takes them as 4 and 5.

To run this again: pcipoke `tools/mach64_86box/` (README there).

## The comparison

The first 86Box patches here are against 86Box master **fc2e44d1c320b24c26abcdbcbb8eea8a5c2c0a71** ("Qt:
Only offer the color scheme option on Linux from Qt 6.10 on [skip ci]"), the later ones against
**9dde9d77cfe0fae3550829cf2c5155097765db5e** (see "Leads followed"); each patch file names its base in
its first lines. They are in [86box-patches/](86box-patches/) (the suite, the dither change and its
tests, the card's differences: independent of each other; the field widths, on top of the card's
differences, against ed0ff7fb6) and
[rage2dvd-86box-scripts/](rage2dvd-86box-scripts/) (analysis hooks, applied after the suite patch).
`mach64-macrun-tests.patch` applies to both bases.

- **Suite:** `Mach64.Macrun` (`tests/video/vid_ati_mach64_macrun_test.c`), a test of 86Box's own
  `tests/video` suite, in [86box-patches/mach64-macrun-tests.patch](86box-patches/mach64-macrun-tests.patch)
  (not applied, not upstream). It links `vid_ati_mach64_accel.c`, `_3d.c` and `_idct.c` as they are,
  with stubs for the host services, and sends every write through `mach64_queue()` (as
  `mach64_ext_writel`/`_writeb` do), running the FIFO in the same thread.
- **Data:** pcipoke `tools/macrun_to_86box.py RUN` packs the run's `results.jsonl` and crops with the
  streams into one file (`RUN/macrun_86box.bin`, 193 MB; layout in the tool's docstring). The card's
  surfaces are rebuilt from the crops (0 outside the bounding box) and every one is checked against the
  logged CRC (7,648 of 7,648 pass). Without the file the test exits 77 (CTest skip).
- The data file for run 20261210-135737 (193 MB; 134 MB zipped) is too large for the repository and is
  not included. It needs the run's crops, which aren't included either.
- **Per case:** a fresh card (GT-B, 4 MB), the same preamble as pcipoke's `rage2_macrun.py` (engine
  reset, VRAM 0–3 MB cleared by one engine fill, the 3D registers zeroed, the driver's inherited 2D
  state), the stream with its VRAM stores, idle, then each surface's CRC against the card's.
- **Differences** are split into coverage (one side 0, VRAM being cleared to 0) and colour (both drawn),
  colour by the largest channel error in the format's own units. `--out DIR` writes `report.tsv`,
  `--images` the card's, 86Box's and a diff picture (red: both drew, differ; yellow: card only; cyan:
  86Box only). The whole run takes about 40 s.
- The comparison's own output is stored with the run in pcipoke, not here:
  `results/20261210-135737/86box/summary.txt` and `report.tsv` (86Box unchanged), `86box-dither/` (with
  the dither change).

## Results [H] [86]

86Box unchanged (before the dither change below). 120 of 2,558 comparable cases are identical; the 2
`geom` edge cases stalled the card and aren't compared. Pixels:

| Group     | Cases | Same | Differ | Coverage card only / 86Box only | Colour ±1  | Colour >1 |
|-----------|-------|------|--------|---------------------------------|------------|-----------|
| chroma    |    40 |    0 |     40 |      68 / 0                     |  1,116,733 |    44,034 |
| combos    |   376 |   12 |    364 |       0 / 0                     | 16,144,096 |     1,956 |
| fog       |    70 |    0 |     70 |     160 / 10                    |  1,783,170 |    11,990 |
| fog2      |    70 |    0 |     70 |     160 / 10                    |  1,783,170 |    11,990 |
| fog3      |    92 |    0 |     92 |     188 / 18                    |  4,152,550 |    15,647 |
| fogorder  |    42 |    0 |     42 |      84 / 0                     |  1,670,046 |     4,158 |
| geom      |    70 |    0 |     68 |       0 / 0                     | 15,415,038 |   143,558 |
| glblend   |   121 |   36 |     85 |   1,348 / 1,542                 |  3,305,906 |   346,162 |
| init      |     9 |    1 |      8 |  27,222 / 0                     |    219,180 |    46,127 |
| mipsweep  |   131 |    2 |    129 |     536 / 1,534                 |  3,223,095 | 2,012,968 |
| multitex  |    20 |    0 |     20 |     166 / 120                   |    391,137 |    88,561 |
| multitex2 |    45 |    0 |     45 |  64,714 / 61,114                |    634,199 |   258,403 |
| prims     |    23 |    3 |     20 |     282 / 198                   |    148,672 |       596 |
| ptrprobe  |   127 |    0 |    127 |   5,040 / 4,284                 |    996,010 |    14,844 |
| snap      |     8 |    0 |      8 |       0 / 0                     |  1,533,720 |       160 |
| state2    |    49 |   18 |     31 |      32 / 0                     |    952,538 |     5,568 |
| tags      | 1,213 |   42 |  1,171 |   1,426 / 47,788                | 37,893,766 |    56,624 |
| tex       |    42 |    6 |     36 |     452 / 734                   |    477,765 |   511,204 |
| texcomp   |    12 |    0 |     12 |   3,800 / 0                     |    265,250 |   155,160 |
| total     | 2,560 |  120 |  2,438 | 105,678 / 117,352               | 92,106,041 | 3,729,710 |

- **Coverage of untextured triangles is right.** `geom`, `snap` and `combos` have no coverage
  differences: 86Box's trapezoid walker, edge pre-step and vertex snap give the card's pixels.
- **Most of the rest is dithering.** Almost every case dithers. Of the 24 cases that don't, 20 are
  identical. With dithering, nearly every difference is one level.
- Leads (see "Leads followed" below for the first three):
  - `init/ctx_bpp32_f0`: at 32 bpp the card draws 13,611 pixels and 86Box nothing. Followed: the
    scissor top isn't clamped to 0, and the alpha byte is written as 0.
  - `tags/int107=0`: 86Box draws 23,280 pixels the card leaves empty. Followed: 13-bit scissors.
  - 1555 alpha bit: in `init` and `prims/render_rects`, 86Box writes 0xFC00 where the card writes 0x7800
    (86Box sets bit 15 and the top red bit). Followed: the alpha bit is written as 0.
  - ~~Open: `multitex2`, large coverage differences both ways.~~ Followed 2026-12-16: the alpha mask
    under filtering and the S/T low bits (see "Texturing").
  - ~~Open: 445 Z surfaces differ in value, none in coverage.~~ Followed 2026-12-16: no Z arithmetic
    difference; the alpha mask kills different textured pixels (see "Z values").

With the dither change (`86box-patches/mach64-rage2-dither.patch`): 122 identical. Only the groups
marked * change; the rest are as above.

| Group      | Cases | Same | Differ | Coverage card only / 86Box only | Colour ±1  | Colour >1 |
|------------|-------|------|--------|---------------------------------|------------|-----------|
| chroma     |    40 |    0 |     40 |      68 / 0                     |  1,116,733 |    44,034 |
| combos     |   376 |   12 |    364 |       0 / 0                     | 16,144,096 |     1,956 |
| fog        |    70 |    0 |     70 |     160 / 10                    |  1,783,170 |    11,990 |
| fog2       |    70 |    0 |     70 |     160 / 10                    |  1,783,170 |    11,990 |
| fog3       |    92 |    0 |     92 |     188 / 18                    |  4,152,550 |    15,647 |
| fogorder   |    42 |    0 |     42 |      84 / 0                     |  1,670,046 |     4,158 |
| geom       |    70 |    0 |     68 |       0 / 0                     | 15,415,038 |   143,558 |
| glblend    |   121 |   36 |     85 |   1,348 / 1,542                 |  3,305,906 |   346,162 |
| init       |     9 |    1 |      8 |  27,222 / 0                     |    219,180 |    46,127 |
| mipsweep * |   131 |    2 |    129 |     536 / 1,534                 |  3,200,499 | 2,009,582 |
| multitex   |    20 |    0 |     20 |     166 / 120                   |    391,137 |    88,561 |
| multitex2  |    45 |    0 |     45 |  64,714 / 61,114                |    634,199 |   258,403 |
| prims      |    23 |    3 |     20 |     282 / 198                   |    148,672 |       596 |
| ptrprobe   |   127 |    0 |    127 |   5,040 / 4,284                 |    996,010 |    14,844 |
| snap       |     8 |    0 |      8 |       0 / 0                     |  1,533,720 |       160 |
| state2 *   |    49 |   19 |     30 |      32 / 0                     |    918,760 |     1,668 |
| tags *     | 1,213 |   43 |  1,170 |   1,426 / 47,788                | 37,859,988 |    52,724 |
| tex        |    42 |    6 |     36 |     452 / 734                   |    477,765 |   511,204 |
| texcomp    |    12 |    0 |     12 |   3,800 / 0                     |    265,250 |   155,160 |
| total      | 2,560 |  122 |  2,436 | 105,678 / 117,352               | 92,015,889 | 3,718,524 |

- `state2/dither2_bpp16` and `tags/int1040=2` become identical, every surface.
- `mipsweep/int1040=2`, textured, still differs: 3,302 pixels off by one level and 15,283 by more
  across its three surfaces (25,898 and 18,669 before).
- Stored with the run in pcipoke, as for the table above (`86box-dither/`).

## 86Box master a8b3f3d (2026-12-18) [H] [86]

86Box bb969a309 ("model the Rage II+DVD's measured 3D and field behaviour") brings most of this file's
rows into the GT-B: alpha 0 and no ARGB4444, saturating colour and Z, the measured blend product, bitwise
codes 6/7, fog as a blend, the per-span diffusion carry and re-dithering, 18-bit edge errors, crossed
edges, the S/T low bits, the 9/8 level rule, the FCN 1/3 eighths, the 3-bit bilinear fraction, the alpha
mask rule, CL8 through the DAC palette, and on the Rage II+ the 13-bit fields, GUI_STAT flags and
readback. The same run replayed through master a8b3f3d19 (the suite patch rebuilt for it, see "Doing this
again"; results in pcipoke `results/20261210-135737/86box-a8b3f3d/`), against the table above with the
dither change ("before"):

| Group     | Cases | Same | Coverage card / 86Box | Colour ±1  | Colour >1 | Same before | Coverage before   | Colour >1 before |
|-----------|-------|------|-----------------------|------------|-----------|-------------|-------------------|------------------|
| chroma    |    40 |    0 | 68 / 0                |  1,098,362 |    41,235 |           0 | 68 / 0            |           44,034 |
| combos    |   376 |   12 | 0 / 0                 | 11,812,572 |         0 |          12 | 0 / 0             |            1,956 |
| fog       |    70 |    0 | 150 / 150             |  1,555,170 |     2,730 |           0 | 160 / 10          |           11,990 |
| fog2      |    70 |    0 | 150 / 150             |  1,555,170 |     2,730 |           0 | 160 / 10          |           11,990 |
| fog3      |    92 |    0 | 194 / 194             |  2,025,850 |     3,591 |           0 | 188 / 18          |           15,647 |
| fogorder  |    42 |    0 | 84 / 0                |  1,189,020 |     1,008 |           0 | 84 / 0            |            4,158 |
| geom      |    70 |    0 | 0 / 0                 | 12,729,626 |   121,342 |           0 | 0 / 0             |          143,558 |
| glblend   |   121 |   36 | 1,720 / 1,240         |  1,934,838 |   273,594 |          36 | 1,348 / 1,542     |          346,162 |
| init      |     9 |    4 | 0 / 0                 |    147,078 |         0 |           1 | 27,222 / 0        |           46,127 |
| mipsweep  |   131 |    2 | 284 / 34              |  4,087,416 |     6,854 |           2 | 536 / 1,534       |        2,009,582 |
| multitex  |    20 |    0 | 54 / 30               |    340,590 |       479 |           0 | 166 / 120         |           88,561 |
| multitex2 |    45 |    0 | 774 / 240             |    600,040 |     1,389 |           0 | 64,714 / 61,114   |          258,403 |
| prims     |    23 |    3 | 46 / 10               |    130,942 |        12 |           3 | 282 / 198         |              596 |
| ptrprobe  |   127 |    0 | 0 / 0                 |    576,026 |         0 |           0 | 5,040 / 4,284     |           14,844 |
| snap      |     8 |    0 | 0 / 0                 |  1,537,570 |         2 |           0 | 0 / 0             |              160 |
| state2    |    49 |   19 | 32 / 0                |    910,536 |       384 |          19 | 32 / 0            |            1,668 |
| tags      | 1,213 |   44 | 1,556 / 1,324         | 37,529,751 |    19,057 |          43 | 1,426 / 47,788    |           52,724 |
| tex       |    42 |    6 | 20 / 20               |    530,854 |   202,018 |           6 | 452 / 734         |          511,204 |
| texcomp   |    12 |    0 | 2,712 / 0             |    265,272 |   155,998 |           0 | 3,800 / 0         |          155,160 |
| total     | 2,560 |  126 | 7,844 / 3,392         | 80,556,683 |   832,423 |         122 | 105,678 / 117,352 |        3,718,524 |

126 cases identical (122 before). Closed by it:

- `ptrprobe`: no coverage difference and nothing over one level (the S/T rule).
- `mipsweep`: colour over one level from 2.0 million to 6,854 (the level rule and FCN 1/3 weights). 250
  of its 284 card-only pixels are one pixel, below.
- `init/ctx_bpp32_f0` (27,222 card-only: the 32 bpp scissor and alpha), `tags`' 47,788 86Box-only
  (13-bit scissors), `combos`' and `snap`'s larger colour errors, most of `multitex2` (64,714 / 61,114).
- `texcomp` and `chroma`'s coverage is the CL8 replay artefact, not 86Box: the card drew entry DAC_MASK
  AND V of an uninitialised palette ([rage2dvd-hardware.md](rage2dvd-hardware.md), "Texturing"), 86Box
  indexes the loaded palette.

Left:

- **Colour ±1, 80.6 million channel values** (92.0 before). **Explained 2026-12-21: 86Box restarts the
  carry at every span, as these notes then said, and the card never does.** It has to carry on from span to
  span, trapezoid to trapezoid and triangle to triangle, and count every walked pixel, scissored and
  Z-failed ones too; drawn that way from the streams' registers, whole cases come out exact
  (rage2dvd-hardware.md, "Dithering"; pcipoke `tools/macrun_diffusion.py`). The restart is right only with
  DITHER_INIT set, which is when 86Box restarted it before bb969a309. Tried in 86Box on 2026-12-22: exact, see "Where 86Box
  stands". The
  notes from before that, for the record: 86Box's diffusion is the rule as first measured,
  but on the macrun triangles the card's levels don't follow it. In `combos/op0_f0_b0_fog0` (a
  plain Gouraud triangle, red falling 0.987 a pixel), the rule applied to 86Box's colour at each pixel
  gives the card's red level for 67% of pixels; with v rounded, with M taken on 8.4 colour, with the
  carry handed from the previous span, or with the best of 16 start carries for each span, no better
  than 49–65%. The first pixel of row 52 is red 31 on the card, 30 by the rule (86Box's colour 252.1;
  31 needs 255, or a carry from the row before, which is what it was; the tries with a carry handed on
  used 86Box's colours, and any difference there stays in the carry from then on).
- **Many of the remaining coverage pixels are this too**: a pixel quantized to 0 on one side counts as
  not drawn. All of `tags`' and 2,694 of `glblend`'s 2,960 are dark pixels one level apart.
- **A few edge pixels per stream geometry**: the same pixel in every case drawing that mesh. 250,102 is
  card-only in every `mipsweep`, `glblend`, `fog` and `multitex` case (170 of `glblend`'s 266 real
  ones); 169,74 is 86Box-only in every `fog` case; `multitex` and `multitex2` have the same nine pixels
  in every case (all of `multitex2`'s 774 / 240). At y 102 86Box draws a span from 199 to 251, so a
  later draw or kill decides that pixel; not followed further.
- `tex` (202,018 over one level), `glblend` (273,594) and `geom` (121,342): explained 2026-12-22 (S/T steps, lighting, rounding, the carry; geom's and tex's
  last ones are slips and the CL8 artefact).
- **The PCI RAGE IIC**, where 86Box treats the IIC (`rage2c`) as the Rage II family except for the
  fields: it keeps 14-bit horizontal scissors on the IIC for Midway TouchMaster II, but a PCI IIC (4756h
  rev 0x7A) measures 13 bits and SC_LEFT_RIGHT 0x1FFF3FFF clips everything on it, scaler included; it
  draws source codes 6/7 bitwise, where that IIC takes them as 4/5; and a CL8 draw without DAC_CNTL bit
  11 there is entry 0 (V = 0). See [rage2c-pci-hardware.md](rage2c-pci-hardware.md). [?] 86Box's
  onboard IIC machines have the AGP part (475Ah), which hasn't been measured.

## Leads followed (2026-12-11) [H] [86]

86Box master 9dde9d77c has the code half of `mach64-rage2-dither.patch` (its commit 78b354f63, "Use
the Rage Pro dither table on the Rage II family") but not the test half: at 9dde9d77c 86Box's own
`Mach64.3D` fails 357 checks (356 "lit component within quantization bounds" and the Bayer stand-in
check) and `Mach64.Dither` fails. [86box-patches/mach64-rage2-dither-tests.patch](86box-patches/mach64-rage2-dither-tests.patch)
is that test and comment half on top of 9dde9d77c; with it every mode passes. `Mach64.Macrun` at
9dde9d77c gives the dither-change table above exactly (122 identical).

86Box upstream doesn't take Mac-specific changes, so what rests only on the Mac driver's streams is
recorded here and in [rage2dvd-hardware.md](rage2dvd-hardware.md), and as code in
[86box-patches/mach64-rage2plus-card.patch](86box-patches/mach64-rage2plus-card.patch).

Three of the leads are the card's. Each was checked by changing 86Box and rerunning the whole suite
against the card's surfaces (no rig time):

- **The 3D engine's horizontal scissors are 13 bits** (`tags/int107=0`). RAVE's GL_ScissorXMax = 0
  makes the driver write SC_LEFT_RIGHT = 0x1FFF0000. 86Box reads the GT-B's horizontal scissors as 14
  bits, so SC_RIGHT 0x1FFF is 8,191 and the scissor is open; the card reads it as 13 bits, −1, and
  clips everything. With 13 bits the case is identical, Z included.
- **A negative scissor top isn't clamped to 0** (`init/ctx_bpp32_f0`). The driver addresses its 32 bpp
  back buffer by Y: DST_Y_X Y 0x4CFD, SC_TOP_BOTTOM 0x4EAA4CCB, all with bit 14 set, so negative as
  15-bit signed (−13,059 and so on). 86Box cuts the scissor top to 0 and draws nothing. The card draws:
  the rows' addresses wrap through VRAM, and with this pitch Y and Y + 32,768 land on the same bytes.
  Taking Y unsigned or 16 bits wide instead fixes this case but breaks `geom` and `snap` (668,608
  card-only pixels), whose negative Y (0x7Fxx) the card treats as negative: Y stays 15-bit signed.
- **3D writes 0 to the alpha bit (1555) and the alpha byte (8888)** (the 0xFC00/0x7800 lead). In
  `ctx_bpp32_f0` the coverage then matches and every pixel differs only in its alpha byte (card 0x00,
  86Box 0xBB, the interpolated alpha). Of the 140 million pixels both drew in 1555 and 8888 surfaces,
  writing 0 leaves 12 where the card has alpha set and 86Box doesn't (all Z-like values on one surface
  of the `mipsweep/int1066` cases, not this rule); writing the interpolated alpha, 86Box had it set on
  31.9 million the card left clear. The alpha bit was most of the ±1 differences (92.0 million pixels
  down to 80.9 million). [?] No 4444 destination in the data.

Caveats:

- What the documents say: the VT/3D RAGE guide (RRG-G02700, 4-82..4-87) gives SC_LEFT/SC_RIGHT as
  signed 13-bit and SC_TOP/SC_BOTTOM as signed 15-bit; the RAGE PRO and Derivatives Programmer's Guide
  (PRG-215R3, which covers the RAGE II, II+, IIC and PRO) gives the device space as −4096..+4095 in X
  and −16384..+16383 in Y (1.4.2, 6.4.2), i.e. the same widths; only the later RAGE LT PRO guide
  (RRG-G03300 5-40) has 14 bits across. The card agrees with the first two.
- [?] Nothing documents 14 bits on the IIC. 86Box made the 3D engine's and the scaler's horizontal
  scissors 14 bits (commit 91f0dda29) because Midway TouchMaster II, which runs only on the IIC, writes
  SC_LEFT_RIGHT 0x1FFF3FFF and draws everything through the front-end scaler: at 13 bits that is −1 to
  −1 and nothing would show. That is an inference from software that worked on real hardware, made in
  the emulator, and it fits a scaler that ignores the scissors as well as one with 14-bit scissors. Nor
  is the chip certain: 86Box's own comments say both that the game's kernel attaches only to the IIC
  (4756h) and that its diag passes only the AGP Rage Pro (4742h), its `dl.r2c` built `-DRAGEPROAGP`, so
  the machine may have shipped with a Rage Pro. (The display server versions 86Box names, 2.03 and
  3.0x, look like Midway's PC-based TouchMaster Infinity of 1999, not the earlier PCB TouchMasters.)
  The streams here are the IIC's replayed on a II+DVD; the patch keeps 14 bits on the IIC until that's
  measured. Since measured on the II+DVD (2026-12-16, "Field widths" below): its scaler is scissored,
  at 13 bits, and 0x1FFF3FFF blanks it. So if TouchMaster II showed anything on real hardware, its
  chip's scissors differ from the II+DVD's: a IIC's, or a Rage Pro's (unmeasured too). Only that chip
  in pcipoke can tell. **Measured on a PCI RAGE IIC (4756h rev 0x7A, 2026-12-17, pcipoke run
  20261217-163158):** the same as the II+DVD, 13 bits signed across in the 2D engine, the 3D engine and
  the scaler, and 0x1FFF3FFF clips everything, scaler included (see
  [rage2c-pci-hardware.md](rage2c-pci-hardware.md)). So on the chip 86Box's comments name, TouchMaster
  II's value would show nothing; 86Box's 14 bits for the IIC have no support from the card. That leaves
  the Rage Pro (the diag's `-DRAGEPROAGP` build) as the likely target of that value, unmeasured. One
  card, one revision: the AGP IICs (4757h, 4759h, 475Ah) aren't measured.
- ~~[?] Only 3D trapezoids are measured; the II+DVD's 2D width is unmeasured.~~ Measured 2026-12-16:
  13 bits, as in 3D, see "Field widths".
- The suite counts a 0 pixel as not drawn, so a black pixel now written as 0x0000 rather than 0x8000
  moves between "colour" and "coverage": the small coverage changes in `fog3`, `glblend`, `multitex`,
  `multitex2` and `tex` below are that, not new coverage differences.

With `mach64-rage2plus-card.patch` (86Box 9dde9d77c, the 3D Rage II+ only, not the IIC or the Rage Pro):
126 identical. `init/ctx_bpp32_f0`, `ctx_bpp32_f4`, `ctx_bpp16_f16` and `tags/int107=0` become
identical. Groups marked * change against the dither-change table above.

| Group       | Cases | Same | Differ | Coverage card only / 86Box only | Colour ±1  | Colour >1 |
|-------------|-------|------|--------|---------------------------------|------------|-----------|
| chroma      |    40 |    0 |     40 |      68 / 0                     |  1,116,733 |    44,034 |
| combos *    |   376 |   12 |    364 |       0 / 0                     | 11,809,216 |     1,956 |
| fog *       |    70 |    0 |     70 |     160 / 10                    |  1,782,490 |    11,990 |
| fog2 *      |    70 |    0 |     70 |     160 / 10                    |  1,782,490 |    11,990 |
| fog3 *      |    92 |    0 |     92 |     204 / 10                    |  2,329,076 |    15,647 |
| fogorder *  |    42 |    0 |     42 |      84 / 0                     |  1,210,314 |     4,158 |
| geom *      |    70 |    0 |     68 |       0 / 0                     | 12,747,760 |   143,558 |
| glblend *   |   121 |   36 |     85 |   1,416 / 1,522                 |  1,981,346 |   346,162 |
| init *      |     9 |    4 |      5 |       0 / 0                     |    147,114 |        27 |
| mipsweep *  |   131 |    2 |    129 |     536 / 1,534                 |  3,180,827 | 2,009,582 |
| multitex *  |    20 |    0 |     20 |     174 / 120                   |    331,905 |    88,561 |
| multitex2 * |    45 |    0 |     45 |  64,730 / 61,114                |    587,091 |   258,403 |
| prims *     |    23 |    3 |     20 |     282 / 198                   |    139,662 |       596 |
| ptrprobe    |   127 |    0 |    127 |   5,040 / 4,284                 |    996,010 |    14,844 |
| snap        |     8 |    0 |      8 |       0 / 0                     |  1,533,720 |       160 |
| state2      |    49 |   19 |     30 |      32 / 0                     |    918,760 |     1,668 |
| tags *      | 1,213 |   44 |  1,169 |   1,426 / 1,228                 | 37,541,050 |    29,444 |
| tex *       |    42 |    6 |     36 |     452 / 724                   |    458,817 |   511,204 |
| texcomp     |    12 |    0 |     12 |   3,800 / 0                     |    265,250 |   155,160 |
| total       | 2,560 |  126 |  2,432 |  78,564 / 70,754                | 80,859,631 | 3,649,144 |

- `Mach64.3D`'s expectations aren't updated for the patch: with it, 9,894 checks fail (most from its
  8888 test surfaces expecting the interpolated alpha). It documents the card; it isn't for upstream as
  it stands.

## Field widths (2026-12-16) [H] [86]

pcipoke's `rage2_fields` suite (runs 20261216-090050 and 20261216-090502) measured the card's
coordinate and scissor fields directly, by register readback, GUI_STAT's scissor flags and small draws
through each engine; what the card does is in [rage2dvd-hardware.md](rage2dvd-hardware.md),
"Coordinate and scissor fields". Against 86Box master ed0ff7fb6, which no `mach64` commit since
fc2e44d1c touches here:

| Behaviour                              | RAGE II+DVD                                      | 86Box (GT-B)                                         |
|----------------------------------------|--------------------------------------------------|------------------------------------------------------|
| 2D horizontal scissors                 | 13-bit signed                                    | 14 bits (`vid_ati_mach64_accel.c`, after the LT PRO) |
| 3D horizontal scissors                 | 13-bit signed                                    | 14 bits (`SC_X_BITS`; 13 with the card patch)        |
| Scaler horizontal scissors             | 13-bit signed                                    | 14 bits (`SC_X_BITS`)                                |
| Scaler at x < 0 or y < 0               | drawn: end of the row above, before the surface  | dropped, whatever the scissors                       |
| Scaler height                          | 15 bits                                          | 13 bits (`dst_height_width & 0x1fff`)                |
| 3D outside the row                     | drawn: row above (x < 0), next row (past pitch)  | scissors cut to 0..pitch−1                           |
| Crossed trapezoid edges                | the row runs on from the lead, X wrapping        | skipped                                              |
| GUI_STAT scissor flags, dword read     | bits 8–11, 13-bit scissors                       | bits 4–7, 14-bit (`mach64_3d_gui_stat`)              |
| Packed registers' readback             | 0 (DST_Y_X, SC_LEFT_RIGHT, DST_X_Y ...)          | as written                                           |
| DST_X, SC_LEFT ... readback            | the field's bits (13 or 15)                      | the 16-bit half as written                           |
| DST_BRES_LNTH write: DST_WIDTH/HEIGHT  | WIDTH = bits 14:0, HEIGHT = bits 30:16           | WIDTH = bits 12:0, HEIGHT unchanged                  |

A PCI RAGE IIC (4756h rev 0x7A, run 20261217-163158) measures the same as the II+DVD in every row of
this table, so 86Box's 14-bit IIC/GT-B scissors are wrong on that chip too; see
[rage2c-pci-hardware.md](rage2c-pci-hardware.md).

Where 86Box agrees with the card: X 13 bits and Y 15 bits signed in DST_Y_X and in drawing, wrapping;
a fill's width 13 bits and height 15 (2D); TRAIL_X 13-bit signed, kept when bit 31 is clear; a left to
right span [lead, trail); DST_X_Y and DST_WIDTH_HEIGHT with X and width in the low halves.

- 86Box's 14 bits come from the RAGE LT PRO guide's DP_SET_GUI_ENGINE, which opens the scissors with
  SC_RIGHT 0x1FFF; on this card that is −1 and clips everything. Its own tests encode the 14 bits for
  the GT-B: `Mach64.Accel`'s "a fill after DP_SET_GUI_ENGINE" and `Mach64.3D`'s "signed GUI scissor
  comparisons" (flags at bits 4–7).
- The macrun streams stay within the ranges where these don't matter: with all of them changed for the
  II+ only, `Mach64.Macrun` gives the card-patch table above to the pixel (126 identical).
- As code: [86box-patches/mach64-rage2plus-fields.patch](86box-patches/mach64-rage2plus-fields.patch),
  on top of `mach64-rage2plus-card.patch` (base ed0ff7fb6; not for upstream). With it `Mach64.Accel`
  fails 3 checks and `Mach64.3D` 18 more than with the card patch alone, all of them the tests named
  above. It doesn't model the DST_BRES_LNTH aliasing.

## The front-end scaler (2026-12-22) [H] [86]

By reading 86Box master 8c2fced (`mach64_scaler_draw` in `vid_ati_mach64_3d.c`); replayed since, see "Where 86Box stands". What the cards do is in
[rage2dvd-hardware.md](rage2dvd-hardware.md), "The front-end scaler". It has the registers, the signed 21-bit starts, the repeated edge, the
mirrored directions, the 4-bit weights and the order (down, then across) right. Different:

| Behaviour                           | RAGE II+DVD and PCI RAGE IIC                                 | 86Box                                          |
|-------------------------------------|--------------------------------------------------------------|------------------------------------------------|
| Rounding of each filter step        | the two products cut to half units, then the sum rounded     | the exact sum rounded                          |
| Alpha for the blender (TEX_MAP_AEN) | the next source pixel's, unfiltered                          | the filtered alpha                             |
| Alpha mask while filtering          | the source pixel closest to the position                     | the source pixel at the position, rounded down |
| Diffusion carry                     | runs on from row to row                                      | starts again at every row                      |
| Increments of 16 and more           | part of a signed 21-bit remainder: stop now and then or wrap | 8 integer bits, as written                     |
| SCALE_VACC afterwards               | the last row's fraction, plus 1.0 if it reached a new row    | the start plus height × increment              |

## 3D registers (2026-12-16) [H] [86]

pcipoke's `rage2_3d_regs` suite (run 20261216-093741) read back 53 3D registers after pattern writes at
SCALE_3D_FCN 0 and 3, and every edge and interpolator register before and after 22 small shaded
trapezoids; the card's side is in [rage2dvd-hardware.md](rage2dvd-hardware.md), "3D registers". Against
86Box master ed0ff7fb6 (its source read; its walk modelled in `tools/rage2_3d_regs_report.py`):

Where 86Box agrees: the colour, alpha, Z and S/T fields and their readback masks (S.8.12 in 24:4,
S.16.12 in 28:0, S/T 26:0, 27:0 and 25:5); SCALE_PITCH/S_Y_INC, SCALE_X_INC/RED_X_INC and
SCALE_Y_INC/GREEN_X_INC as one register at two addresses; the edge walk in all 22 cases (steps before the
first row with a positive error and a negative DEC, the zero-error tie by BRES_SIGN, the registers left
after); colour, alpha and Z stepping by rows × Y_INC + lead steps × X_INC, wrapping in their fields.

| Behaviour                                                                       | RAGE II+DVD                                                      | 86Box (GT-B)                |
|---------------------------------------------------------------------------------|------------------------------------------------------------------|-----------------------------|
| Accumulators written with SCALE_3D_FCN 0                                        | ignored (the *_START, XINC_START, S/T Y_INC, SCALE_VACC)         | taken                       |
| Edge terms, TEX offsets, Z_OFF_PITCH, Z_CNTL, TEX_SIZE_PITCH, DST_CNTL readback | masked (18, 23, 30, 7, 12, 17 bits)                              | as written                  |
| DST_CNTL bit 16                                                                 | not kept                                                         | BRES_SIGN_AUTO for 3D lines |
| Drawn colour, integer 0x100..0x12C (bit 24 set)                                 | 255 (saturated)                                                  | 0 (taken as negative)       |
| Drawn colour, integer 0x1F8..0x1FF                                              | 0                                                                | 0                           |
| Z written, integer 0x10000 and up (65536+)                                      | 0xFFFF (saturated)                                               | 0                           |
| S in a shaded trapezoid                                                         | unchanged                                                        | walked, second order        |
| T in a shaded trapezoid, lead stepping right                                    | one step right: T_XINC_START instead of T_Y_INC; two: one X step | one X step a lead step      |
| S/T when texturing                                                              | walked, second order                                             | the same                    |

- The saturation matters wherever an interpolator runs past 255 inside a triangle (a bright Gouraud
  edge, or the set-up overshooting at a thin end): 86Box draws black there, the card full intensity.
  86Box's own comment calls any value with bit 24 set negative; on the card only the top of that
  range is (0x1F8..0x1FF drew 0, 0x100..0x12C drew 255; the boundary is halfway, at 0x180, measured 2026-12-22). Z is the
  same story at 65536: the card writes 0xFFFF, 86Box 0. (run 20261216-094503, `rage2_3d_st.py`)
- The S/T differences only show with the shading function, where S/T aren't used for anything: with
  texturing (the follow-up, one S/T register set at a time under six lead patterns) S and T walk exactly
  as 86Box walks them.

## Trapezoid walk (2026-12-16) [H] [86]

pcipoke's `rage2_stall` suite (runs 20261216-095323 and 20261216-095909); the card's side is in
[rage2dvd-hardware.md](rage2dvd-hardware.md), "Trapezoid walk". The macrun stall in geom `edge_cases`
is a triangle that takes the card about 0.98 s. 86Box agrees on the spans of a 200-row 45-degree triangle and
16 variants of it, on lead = trail drawing nothing and on the zero-error tie. Where it doesn't:

| Behaviour                                 | RAGE II+DVD                                  | 86Box (GT-B)                                  |
|-------------------------------------------|----------------------------------------------|-----------------------------------------------|
| Edge error arithmetic                     | 18 bits, wrapping                            | 18-bit fields sign-extended, then summed wide |
| An edge term outside ±131,071 (phase 383) | wraps back: the triangle draws as meant      | a positive DEC: one step a row; other edges   |
| Time to draw                              | every pixel walked, a clock each (15 ns)     | immediate                                     |
| Crossed rows                              | everything but [trail, lead)                 | nothing                                       |

- Phase 383 by the card's rule ends with DST_X 2372, by 86Box's at −3192 (and its first trapezoid at
  −900, not −1805): its two edges with terms of ±144,000 walk differently. `edge_cases` wasn't in the
  comparison ("Results") because the replay had given up on it; with the 18-bit wrap it can be.

## Alpha writes (2026-12-16) [H] [86]

pcipoke `rage2_alpha.py` (62 cases; [rage2dvd-hardware.md](rage2dvd-hardware.md), "Alpha writes")
settles the lead in "Leads followed": the card writes alpha 0, it doesn't keep the destination's.

| What                              | Card                                         | 86Box (ed0ff7fb6)                                     |
|-----------------------------------|----------------------------------------------|-------------------------------------------------------|
| ARGB1555 bit 15 of a 3D pixel     | 0, always                                    | alpha ≥ 128                                           |
| ARGB8888 alpha byte of a 3D pixel | 0, always                                    | the alpha (iterator, texel or blend result)           |
| blend ZERO/ONE over alpha set     | colour kept, alpha cleared                   | pixel unchanged                                       |
| factor codes 6/7                  | a OR other, 255 − (a AND other) (bitwise)    | 255 (ONE)                                             |
| fog (ALPHA_FOG_EN 2)              | the blend factors with DP_FRGD_CLR as dst    | lerp towards DP_FRGD_CLR by alpha, factors ignored    |
| ARGB4444 destination (15)         | the 3D engine stalls                         | draws 4444                                            |
| TEX_AMASK_AEN, TEX_MAP_AEN        | as 86Box: mask drops, texel alpha blends     | the same                                              |

86Box's alpha matched the card on 256 of 512 pixels in the plain ARGB1555 cases (the rows below 128) and
65 of 512 in ARGB8888 (alpha 0 pixels). The fix is one line per format in `mach64_3d_pack()` for the
RAGE II family (no alpha in the 3D write), which the replay figures above already measured. Fog, codes
6/7 and the blend arithmetic: "Blending and fog" below.

## Blending and fog (2026-12-16) [H] [86]

pcipoke `rage2_blend.py` (80 cases, 3,932,160 channel values, all explained;
[rage2dvd-hardware.md](rage2dvd-hardware.md), "Blending and fog").

| What            | Card                                                    | 86Box (ed0ff7fb6, `mach64_3d_blend()`)         |
|-----------------|---------------------------------------------------------|------------------------------------------------|
| a term          | T(x, f): (x (f + 1)) >> 8 or one below (measured table) | x f, both terms summed, then (sum + 127) / 255 |
| the sum         | the two terms added, then saturated                     | saturated after the division                   |
| codes 6, 7      | a OR other, 255 − (a AND other)                         | 255                                            |
| fog             | factor fields apply, DP_FRGD_CLR in place of dst        | lerp(fog, src, alpha), factor fields ignored   |
| dst read in fog | no                                                      | no                                             |

Against the card's single terms 86Box's rounding gets 65% (SRCALPHA/ZERO) and 58% (ZERO/INVSRCALPHA) of
channel values, and 34–36% of the driver's SRCALPHA/INVSRCALPHA. The card's product, ((x (F >> 4) >> 3) + (x (F & 15) >> 7)) >> 1 with
F = f + 1 (rage2dvd-hardware.md, "Blending and fog"), makes it exact; for 86Box that goes in `mach64_3d_blend()` and in the fog
path. [?] Whether the Rage Pro (which
86Box shares this code with) has the same product is unmeasured.

## Z values (2026-12-16) [H] [86]

With the card patch 444 Z surfaces differ, none in coverage. Followed in two steps.

**On the card:** pcipoke `rage2_z.py` (81 cases; [rage2dvd-hardware.md](rage2dvd-hardware.md), "Z per
pixel"): Z is the plane, truncated, shaded or textured, 8,226 of 8,226 pixels. That is 86Box's
`mach64_3d_s16_12_depth()` of its walk, so the arithmetic agrees.

**In the replay** ([rage2dvd-86box-scripts/analysis-hooks-z.patch](rage2dvd-86box-scripts/analysis-hooks-z.patch):
dumps the differing Z pixels with the trapezoid that wrote each, then logs every Z test and every texture
kill at those pixels):

- 99.5% of the 136 million drawn Z values agree; `geom` (untextured) differs on 10 pixels.
- In `mipsweep` and `tex` (626,742 differing values), every value the card wrote is a depth 86Box also
  computed at that pixel: 316,819 of them for a pixel whose texture stage 86Box killed, the rest depths it
  tested; the 1,589 holes (one side kept the cleared 0xFFFF) are kills on one side.
- Every group with differences uses TEX_AMASK_AEN (mode 0: a texel with its alpha bit clear drops the
  pixel), and the differing pixels sit where a textured triangle lies over a nearly coplanar untextured
  one (Z test LESS), so a kill on one side and not the other decides which value stays.

So the Z differences are texture sampling: the card and 86Box read different texels at those pixels, and
the alpha bit differs. That belongs with filtering and LOD (`mipsweep`, `tex`, `texcomp`), not with Z.

## Texturing (2026-12-16) [H] [86]

pcipoke `rage2_tex.py` (eight runs, 20261216-143152 to -154900;
[rage2dvd-hardware.md](rage2dvd-hardware.md), "Texturing: addressing, mip level, palette" and "Texturing:
filtering and blending between levels").

| What                             | Card                                                  | 86Box (ed0ff7fb6)                             |
|----------------------------------|-------------------------------------------------------|-----------------------------------------------|
| S/T first-order increments       | without their low 5 bits, at every step               | in full                                       |
| S/T second-order terms           | in full                                               | in full                                       |
| Mip level L from (largest step)  | 9/8 × 2^(L − 1) texels                                | √2 × 2^(L − 1) (106/256 of the way)           |
| Minifying from                   | a step of 1.0                                         | more than 1.0                                 |
| Bilinear fraction                | 3 bits (eighths)                                      | 8 bits                                        |
| TEX_BLEND_FCN 2 alone, magnified | nothing drawn (first noted as point sampled, wrongly) | nothing drawn (since bb969a309 point sampled) |
| Alpha mask while filtering       | the point-sampling texel's alpha bit                  | bit 0 of the filtered alpha                   |
| FCN 1 weight of level L + 1      | eighths of the octave: 32k − 16 (k ≥ 1), 0            | linear fraction of rho in the octave, 8 bits  |
| FCN 3                            | level floor(log2 step), alpha (256 − W) & 0xFF        | the other level by √2, alpha the distance     |
| CL8 palette                      | the DAC (screen) palette, by DAC ports or TEX_PALETTE | its own store, from TEX_PALETTE only          |
| CL8 without DAC_CNTL bit 11      | entry DAC_MASK AND V for every texel (V varies)       | indexed as usual                              |
| Addressing, wrap, TEX_k_OFF      | as 86Box                                              | —                                             |

- The level rule moves the boundaries between levels down by about a fifth (from 1.414 to 1.125 of each
  power of two), which is what `tex/mip*` and `mipsweep` show as large colour differences on random
  texels, and as alpha-mask kills in "Z values".
- `tex/cl5` and `cl6` (CL8 through TEX_PALETTE) drew one colour on the card because pcipoke's macrun
  conversion drops writes below 0x100: the Mac driver's DAC_CNTL writes (bits 8, 10, 11 set around the
  palette load and kept through the draws) never reached the card, so bit 11 was clear. That is a replay
  artefact; with them the card indexes the palette. 86Box gets the right colours from its own palette
  store, but a CL8 palette load doesn't change its screen palette as the card's does.
- The alpha-mask rule is the other half of "Z values": 86Box drops a filtered pixel when bit 0 of the
  filtered alpha is clear, which scatters kills along the edges of masked texels; the card drops
  exactly the pixels whose point-sampling texel is masked.
- `mipsweep` and `tex/mip*` use FCN 1 (GL_LINEAR_MIPMAP_*) and FCN 3 passes as well as the level rule, so
  their colour differences are all of the rows above together.
- **`multitex2` and `ptrprobe` come down to two rules above.**
  - Nearly all of `multitex2`'s coverage difference is 8 cases that filter (BILINEAR_TEX_EN, some with
    FCN 2) with TEX_AMASK_AEN: the alpha-mask rule.
  - Nearly all of `ptrprobe`'s is the S/T rule: masked texels' edges one pixel apart.
  - Replayed with both rules switched into 86Box
    ([analysis-hooks-tex.patch](rage2dvd-86box-scripts/analysis-hooks-tex.patch); coverage card only /
    86Box only, against the card patch's table in "Leads followed"):

| Group     | 86Box + card patch  | + alpha-mask rule  | + S/T rule too     |
|-----------|---------------------|--------------------|--------------------|
| multitex2 |  64,730 / 61,114    |   2,618 / 1,578    |     986 / 228      |
| ptrprobe  |   5,040 / 4,284     |   5,040 / 4,284    |     504 / 0        |
| multitex  |     174 / 120       |     174 / 120      |      66 / 30       |
| tex       |     452 / 724       |     452 / 724      |     368 / 642      |
| total     |  78,564 / 70,754    |  16,452 / 11,218   |  12,822 / 8,176    |

  - The S/T rule alone (without the mask) changes little in `multitex2`: 64,426 / 60,564.
  - `texcomp`'s 3,800 card-only pixels (3,848 with both rules) and `mipsweep`'s 536 / 1,534 barely move.
    The level rule and the FCN 1/3 weights above aren't switched in, so they're the first suspects. What
    is left of `multitex2` and `ptrprobe` hasn't been looked at.

## Dithering [A]

SCALE_3D_CNTL bit 2 is DITHER_EN and bit 1 SCALE_DITHER (86Box's names): set, an ordered table; clear,
"error diffusion". The Mac extension's 3D context is low bits 0x5 (DITHER_EN, no SCALE_DITHER) in 2,533
of the 2,560 cases. SCALE_DITHER is set only for RAVE tag 1040 = 2 (`tags/int1040=2`,
`state2/dither2_bpp16`, both untextured Gouraud; `mipsweep/int1040=2`, textured).

### Ordered (SCALE_DITHER set): the Rage Pro's table

About 16,000 pixels per channel at 555, from `tags/int1040=2`.

- **The rank table is the Rage Pro's**, 4 wide by 8 tall, indexed by the engine's X and Y in the
  destination. The back buffer at 0x101000 doesn't start on a row of the address space (row 822 + 256
  px), and the table lines up with engine coordinates, unshifted, not with the VRAM address:

  ```
  { 15, 7, 13, 5 }, { 3, 11, 1, 9 }, { 12, 4, 14, 6 }, { 0, 8, 2, 10 },
  { 13, 5, 15, 7 }, { 1, 9, 3, 11 }, { 14, 6, 12, 4 }, { 2, 10, 0, 8 }
  ```

  Found without trusting 86Box's colour exactly: the mean of (output level − v/8) per cell, minus the
  smallest, ×16, comes out within about 1 of these ranks in every cell (a constant interpolator bias
  cancels).
- **The arithmetic is the Rage Pro's too**: q = min(31, (M(v) + rank) >> 4), with M(v) = 2v − (v >> 4) +
  (v >> 7) for red and blue, and the same less 1 for green where bit 3 of v is set and bit 6 clear. v
  is the 8-bit component; extra interpolator fraction bits make it worse.

  | Model                                    | Red    | Green  | Blue   |
  |------------------------------------------|--------|--------|--------|
  | Rage Pro rank table and M(v)             | 99.30% | 99.19% | 99.28% |
  | Same table, plain truncation (2v + rank) | 74.8%  | 67.8%  | 68.1%  |
  | 86Box's 4×4 Bayer stand-in               | 48.1%  | 46.8%  | 46.9%  |

  (The red and blue rows use M without the green correction, the green row with it. With the
  correction on red or blue, or without it on green, about 97.5%.)
- **In 86Box:** using the Rage Pro table on the GT-B (`measured` in `mach64_3d_pack()`) makes
  `tags/int1040=2` and `state2/dither2_bpp16` identical to the card, every surface. The same patch
  ([86box-patches/mach64-rage2-dither.patch](86box-patches/mach64-rage2-dither.patch), not applied) moves the Bayer stand-in's unit test to
  the original 3D Rage, adds a GT-B test against the Rage Pro 555 expectation, and fixes a trapezoid
  test's hard-coded Bayer bounds; all eight `mach64_3d_tests` modes pass.
- ~~**565 is not measured** on the RAGE II.~~ Measured 2026-12-16 (pcipoke `rage2_dither.py`, every v in
  every cell): the Rage Pro's 565 rule, 6-bit green included, exactly; see
  [rage2dvd-hardware.md](rage2dvd-hardware.md), "Dithering".

### Error diffusion (SCALE_DITHER clear): solved on the card (2026-12-16)

Flat and ramped spans on the card (pcipoke `rage2_dither.py`, run 20261216-100748; rule in
[rage2dvd-hardware.md](rage2dvd-hardware.md), "Dithering"): the same M(v) as the ordered mode, with the
rank replaced by a per-channel accumulator of M's low 4 bits, in walking order (q = (M + e) >> 4,
e = (M + e) & 15); 14,880 of 14,880 channel values. **Corrected 2026-12-21:** this said the accumulator
restarts at every span. It doesn't: it runs on through spans, trapezoids and triangles, and undrawn pixels
add to it too (the spans measured here couldn't tell, being multiples of 16 pixels wide). That accounts for what the analysis below
saw: the −0.5 mean (truncation of M/16) and the ±1 moves (the carries), and why no position pattern
or 1D model on v/8 fitted. 86Box's diffusion (error against the 8-bit expansion of q, carried along the
row, reset only with DITHER_INIT, pixels in ascending X) differs on every count. The rule as corrected
reproduces the macrun triangles exactly (rage2dvd-hardware.md, "Dithering").

The analysis from the macrun surfaces, kept for the record:

About 4.76 million untextured, unblended pixels from the `geom` group.

- **On average it is plain truncation**: mean output level − v/8 is −0.50, as for floor(v/8). Real error
  diffusion averages to 0, and so does 86Box's, which is therefore half a 5-bit level brighter than the
  card on average.
- On top of truncation, some pixels move one level up or down. Which way depends on where v falls
  between two levels:

  | Fraction of v/8 | Down one | Truncated | Up one |
  |-----------------|----------|-----------|--------|
  | 0/8–1/8         | 0.448    | 0.552     | 0.000  |
  | 1/8–2/8         | 0.319    | 0.679     | 0.001  |
  | 2/8–3/8         | 0.202    | 0.785     | 0.013  |
  | 3/8–4/8         | 0.110    | 0.842     | 0.048  |
  | 4/8–5/8         | 0.048    | 0.839     | 0.114  |
  | 5/8–6/8         | 0.015    | 0.776     | 0.209  |
  | 6/8–7/8         | 0.002    | 0.674     | 0.325  |
  | 7/8–8/8         | 0.000    | 0.548     | 0.452  |

  As if a zero-mean noise, mostly within ±1 level and peaked at 0, were added before truncating.
- **Not a position pattern:** given (v, X mod N, Y mod N) the output is no more predictable at N = 2 to
  32 than at N = 1 (25% disagree with the majority until the keys outnumber the pixels).
- **Not simple 1D diffusion:** scan direction (X up, X down, lead-edge direction, DST_CNTL bit 14), error
  reset (per span, per trapezoid, never), error rule (against q<<3, the bit-replicated level, the level
  scaled to 255; centred truncation error, half of it), with 0 or 4 fraction bits: none beats 69% exact
  on `geom/any_000_opaque` (one case; the script is slow). Plain truncation alone gets 70.7%; 86Box's
  current diffusion 66.5% over the group.
- Untried: error carried from the row above (2D diffusion), a pseudo-random sequence (LFSR) along the
  span, a dependence on the trapezoid's start. A cheap interim for 86Box: truncate in this mode, which
  at least gets the brightness right.

### Blending over an equal destination (2026-12-16)

86Box keeps a blended component's destination bits where the blend left it equal, in ordered mode
(`mach64_3d_write_dst()`, "a component equal to the destination's keeps the destination's bits", the
Rage Pro being said not to). The card doesn't: it expands the destination by bit replication, blends, and
re-dithers in either mode, so an unchanged colour can come back a level up or down (12 cases, black
added and alpha 0, ARGB1555 and RGB565, 36,864 of 36,864 channel values by that rule;
[rage2dvd-hardware.md](rage2dvd-hardware.md), "Dithering"). Like the Rage Pro.

## Doing this again

- For everything but the macrun streams: pcipoke `tools/mach64_86box/` builds 86Box's engine as a program that takes register writes and gives back VRAM, and compares the
  recorded suites with the cards. It also builds from a tree with `analysis-card-rules.patch` applied, which has a switch for every rule (`CARD=`).

[rage2dvd-86box-scripts/](rage2dvd-86box-scripts/):

- `analysis-hooks-3d.patch` adds three hooks to `vid_ati_mach64_3d.c`: per trapezoid, per span (y,
  first, end, lead direction, DST_CNTL, SCALE_3D_CNTL) and per pixel write (VRAM address, X, Y, the
  interpolators as S.8.16, textured/blend flags). `analysis-hooks-macrun.patch` gives the macrun
  suite `--dump FILE` (each final pixel's pre-dither colour with the card's and 86Box's pixel) and
  `--events FILE` (every write in order, with spans and a last-writer flag). Both apply on top of
  86Box fc2e44d1c plus `mach64-macrun-tests.patch`. Analysis only, not for upstream.
- `dither_determinism.py`, `dither_cells.py`, `dither_models.py`: on a `--dump` file (numpy).
  `diffusion_models.py`: on an `--events` file (pure Python, slow: one to three cases).
- `analysis-hooks-tex.patch` (same base as the Z patch, apply one or the other): `CARD_ST=1` steps S/T
  as the card does and `CARD_AMASK=1` masks filtered pixels as the card does, so a replay shows what is
  left once each rule is in.
- `analysis-hooks-z.patch` (base ed0ff7fb6 with the card, fields and suite patches): `ZDUMP=FILE` writes
  every differing Z pixel with the trapezoid that last wrote it; a second run with `ZWATCH=` (the
  dump's case and address columns) and `ZLOG=FILE` logs every Z test and texture kill at those pixels.
  Build the suite standalone with gcc (the suite, `vid_ati_mach64_accel.c`, `_3d.c`, `_idct.c`;
  `-I src/include -I src/cpu -I src -lz -lm -lpthread`).
- `86box-patches/mach64-macrun-tests.patch` is rebased on master a8b3f3d19 (2026-12-18): since bb969a309
  the 3D engine needs `video_6to8`, which the suite now defines. A full run on it: `git archive HEAD src
  tests` into a scratch directory, `git apply` the patch (it still applies to d676a6aac), build as above, `./macrun --data
  RUN/macrun_86box.bin --out DIR` (41 s). The analysis hook patches are still on their old bases.

Lessons:

- Clear and scissor everything a test reads back. A second trapezoid outside the first one's scissor
  drew nothing, and the read-back showed a previous case's pixels, the same in both cases: it looked
  like the card restarting its S/T walk.
- When fitting where a rounding happens (at load, once a row, at every step), build one case per pair
  of candidates that puts an edge one pixel apart under them; a general case fits all of them.

- When one value differs, log every candidate the emulator computed at that pixel (each test, each
  kill), not just the final one: in "Z values" the card's Z matched a depth 86Box had computed and then
  thrown away, which moved the question from Z to texturing.

- Compare against the card's final surfaces first: no rig time, every case, 40 s a run. Record a run
  for stream-level comparison only when a surface difference needs it.
- To find a dither table, don't fit thresholds against the emulator's colour: average the lift per
  cell. An error in the emulator's interpolation is the same in every cell and drops out.
- Check the mean before modelling noise, but don't stop there: the −0.5 mean lift looked like truncation
  plus noise, and flat spans on the card later showed it was diffusion whose carry starts at 0 on every
  span. Flat, known values on the card answer in one run what fits to a replay's colour can't.
- Only `SCALE_DITHER` cases say anything about the table; check which mode the driver actually uses
  before tuning one.
