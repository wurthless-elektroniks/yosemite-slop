# RAGE II+DVD vs 86Box's mach64 3D (2026-12-10)

The macrun RAGE IIC streams that ran on the real RAGE II+DVD (pcipoke run 20261210-135737, see
[rage2dvd-hardware.md](rage2dvd-hardware.md)) replayed through 86Box's Rage II+ draw engine, and the
surfaces compared with what the card drew. Also: what the comparison taught about the RAGE II's
dithering, and how to do this kind of analysis again.

Tags: **[H]** the card (run 20261210-135737); **[86]** 86Box master at fc2e44d1c (9dde9d77c in "Leads
followed"), its mach64 3D engine (`vid_ati_mach64_3d.c`) unchanged unless stated; **[A]** analysis of the card's pixels against 86Box's
pre-dither colour for the same pixel (scripts below); **[?]** unconfirmed.

## The comparison

The first 86Box patches here are against 86Box master **fc2e44d1c320b24c26abcdbcbb8eea8a5c2c0a71** ("Qt:
Only offer the color scheme option on Linux from Qt 6.10 on [skip ci]"), the later ones against
**9dde9d77cfe0fae3550829cf2c5155097765db5e** (see "Leads followed"); each patch file names its base in
its first lines. They are in [86box-patches/](86box-patches/) (the suite, the dither change and its
tests, the card's differences; independent of each other) and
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
  - Open: `multitex2`, large coverage differences both ways.
  - Open: 445 Z surfaces differ in value, none in coverage.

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
  measured.
- [?] Only 3D trapezoids are measured. 86Box gives the GT-B's 2D engine 14-bit scissors (after the RAGE
  LT PRO guide); the II+DVD's 2D width is unmeasured.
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
- **565 is not measured** on the RAGE II: the patch gives it the Rage Pro's 565 rule by analogy [?].

### Error diffusion (SCALE_DITHER clear): open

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

## Doing this again

[rage2dvd-86box-scripts/](rage2dvd-86box-scripts/):

- `analysis-hooks-3d.patch` adds three hooks to `vid_ati_mach64_3d.c`: per trapezoid, per span (y,
  first, end, lead direction, DST_CNTL, SCALE_3D_CNTL) and per pixel write (VRAM address, X, Y, the
  interpolators as S.8.16, textured/blend flags). `analysis-hooks-macrun.patch` gives the macrun
  suite `--dump FILE` (each final pixel's pre-dither colour with the card's and 86Box's pixel) and
  `--events FILE` (every write in order, with spans and a last-writer flag). Both apply on top of
  86Box fc2e44d1c plus `mach64-macrun-tests.patch`. Analysis only, not for upstream.
- `dither_determinism.py`, `dither_cells.py`, `dither_models.py`: on a `--dump` file (numpy).
  `diffusion_models.py`: on an `--events` file (pure Python, slow: one to three cases).

Lessons:

- Compare against the card's final surfaces first: no rig time, every case, 40 s a run. Record a run
  for stream-level comparison only when a surface difference needs it.
- To find a dither table, don't fit thresholds against the emulator's colour: average the lift per
  cell. An error in the emulator's interpolation is the same in every cell and drops out.
- Check the mean before modelling noise: a mean lift of −0.5 said truncation, not diffusion, before any
  model was tried.
- Only `SCALE_DITHER` cases say anything about the table; check which mode the driver actually uses
  before tuning one.
