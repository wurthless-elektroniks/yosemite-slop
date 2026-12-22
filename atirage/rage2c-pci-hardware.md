# RAGE IIC PCI on real hardware (pcipoke, 2026-12-17 to 2026-12-22)

A PC RAGE IIC PCI card in the pcipoke rig, measured where it differs from the RAGE II+DVD in
[rage2dvd-hardware.md](rage2dvd-hardware.md). Everything that file says holds for this card unless this
one says otherwise; where the IIC was checked and matched, that is noted here briefly. pcipoke itself
lives in its own repository; the run directories named here are under its `results/`.

Tags: **[H]** measured on the card (pcipoke run named); **[E]** the card's BIOS POST run in an x86
emulator (pcipoke `tools/mach64_bios_run.py`); **[?]** unconfirmed.

## The card [H]

| Item           | Value                                                                                    |
|----------------|------------------------------------------------------------------------------------------|
| PCI            | 1002:4756 rev **0x7A**, class 030000; subsystem **1002:0084 at power-on**                |
| CONFIG_CHIP_ID | 0x7A004756 (chip class 0)                                                                |
| BARs (rig)     | BAR0 16 MB memory (aperture), BAR1 256-byte I/O, BAR2 4 KB memory, ROM 128 KB            |
| BIOS           | ATI MACH64 BIOS P/N 113-61801-101, 2000/01/12, "BK3.11a/3.097 gt618.01", 32 KB image     |
| Config string  | `MACH64GVPCIMTSDU` at 0xEB ("SD" = SDRAM, where the II+DVD's says "SG")                  |
| Memory         | 2 chips marked "ATI TAIWAN / 236YH160206 / 1198065 / 0031AA", SDRAM, 4 MB                |
| Crystal        | marked "A143K9E" (the BIOS assumes 14.32 MHz)                                            |
| BIOS chip      | socketed QFP flash, labelled "RAGE2C PCI 618101 101"                                     |
| Chip date      | 0033AA (mid 2000)                                                                        |
| AMC header     | not fitted, nor the resistor arrays to it: nothing on the multimedia (VIP) bus           |

- The Mac OS 9 3D extension accepts a RAGE IIC only at revision 0x3A (see
  [rage-mac-ati3daccel.md](rage-mac-ati3daccel.md)), so it would refuse this card. The macrun streams
  don't depend on the revision.
- The II+DVD reads subsystem 0000:0000 until its BIOS writes one; this card has 1002:0084 from power-on.

## Power-on state [H]

pcipoke `device-tests/mach64_dump.py` with card set-up skipped, run 20261217-140607. Where it differs
from the II+DVD's power-on dump (run 20261210-131526):

| Register     | RAGE II+DVD | RAGE IIC PCI |
|--------------|-------------|--------------|
| CONFIG_STAT0 | 0x00000017  | 0x00800094   |
| CONFIG_STAT1 | 0x00000000  | 0x00100284   |
| CONFIG_STAT2 | 0x00000000  | 0x80230000   |
| CONFIG_CNTL  | 0x00003502  | 0x00003582   |
| MEM_CNTL     | 0x00081878  | 0x00081838   |
| EXT_MEM_CNTL | 0x00000000  | 0x10000000   |
| GP_IO        | 0x00003F30  | 0x00003FD5   |
| PLL 0x0C     | 0x22        | 0x60         |

- **Memory type 4 (SDRAM)** in CONFIG_STAT0 bits 2:0; the II+DVD's straps read 7 and its BIOS sets 5
  (SGRAM).
- **The PLL index doesn't wrap at 16.** On the II+DVD indexes 0x10–0x1F read back 0x00–0x0F; here they
  are registers of their own: at power-on 0x12 = 0x80, 0x14 = 0x10, 0x15 = 0xF6, 0x16 = 0xCC, 0x17 = 0x43,
  the rest 0. The iMac's IIC FCode writes PLL 0x15–0x17 (see
  [imac-rom-rage-iic-init.md](imac-rom-rage-iic-init.md)). 0x15 to 0x17 are the second PLL, SCLK (see "Clocks" below);
  [?] what 0x12 and 0x14 do.
- The other block 0 registers and PLLs 0x00–0x0F are as on the II+DVD at power-on.

## The BIOS POST [E], confirmed on the card [H]

Captured as for the II+DVD (run 20261217-140607, `bios_init.txt`) and replayed by pcipoke's `_boot.py`.

- **Clocks.** The ROM's clock table has the II+DVD's layout: reference 1432 (14.32 MHz), reference
  divider 31 (II+DVD 33), then 7500 and 8300 where the II+DVD has 6700 twice. The BIOS runs **engine and memory
  from different clocks** (corrected 2026-12-21: 83.1 MHz used to stand here as the engine's):

  | Clock        | RAGE IIC PCI                                                       | RAGE II+DVD                                        |
  |--------------|--------------------------------------------------------------------|----------------------------------------------------|
  | engine, MCLK | 74.8 MHz: SCLK, PLL_GEN_CNTL 0x64 (6:4 = 6), SCLK_FB_DIV 0xA2, / 2 | 66.8 MHz: PLL_GEN_CNTL 0x14, MCLK_FB_DIV 0x9A, / 2 |
  | memory, XCLK | 83.1 MHz: MCLK_FB_DIV 0xB4, PLL_EXT_CNTL 2:0 = 1, / 2              | 66.8 MHz: the same PLL, / 2                        |

  SCLK comes from a second PLL: SCLK_FB_DIV is PLL 0x15 and SPLL_CNTL2, with its post divider, PLL 0x17 (the BIOS
  writes 0x10). ATI's RAGE LT PRO register guide (RRG-G03300) calls MCLK the GUI and 3D engine's clock and XCLK the
  memory's, and has the same MCLK source 6; Linux's atyfb sets up unequal clocks this way too.

  **Measured** (pcipoke `device-tests/rage2_clocks.py`, run 20261221-104133, both cards): the crystal is 14.32 MHz, and the
  engine walks 74.81 million scissored pixels a second against the II+DVD's 66.80 million. That is 0.999 pixels an engine
  clock on both cards, and 1.1199 times as fast where the engine clocks give 1.1198 and the memory clocks 1.2443. So the
  engine does run from SCLK. The memory clock itself is still by the registers only.
  Times for each drawing mode, both cards side by side: rage2dvd-hardware.md, "Time a pixel, by mode".
- **Memory sizing is different.** The II+DVD's BIOS redoes the memory init (DLL, SGRAM mode set) for
  each try and varies EXT_MEM_CNTL bit 29. This BIOS sets the memory up once and then, for each MEM_CNTL
  size code (8, 6, 4, 2, 1 MB), tries MEM_ADDR_CONFIG 0x202, 0x101 and 0 (0x101 and 0 at 2 MB, 0 alone
  at 6 and 1 MB) with **HW_DEBUG bit 18** clear and set, keeping the first that passes its VGA-window
  test.
- **On the card** the first configuration that passes pcipoke's VRAM test, in the BIOS's order, is
  **4 MB, MEM_ADDR_CONFIG 0x202, HW_DEBUG byte 2 = 0x6** (bit 18 set); every 8 and 6 MB try fails, and
  4 MB / 0x202 with bit 18 clear fails only on high dwords of 64-bit words (runs 20261217-142333 and
  -152524; the same both boots). [?] Whether the card's own BIOS picks the same: not yet read back.
- **EXT_MEM_CNTL bit 28 reads 1**: 1 at power-on and still 1 after the BIOS writes 0xE0 to byte 3, so
  EXT_MEM_CNTL reads 0xF0010001 after the init (read-only).
- GEN_TEST_CNTL bit 3 reads 1 at power-on, as on the II+DVD.

## HW_DEBUG bit 18 [H]

Only the known effect is recorded: this is set-up, not drawing behaviour. pcipoke
`device-tests/rage2_vram.py`, run 20261217-152524.

- With bit 18 clear (HW_DEBUG = 0x0000000B, as the macrun streams write it), **the high 32 bits of
  every 64-bit VRAM word read back wrong**, for host writes through the
  aperture and for 2D engine fills alike (8,192 of 8,192 high dwords, 0 of 8,192 low dwords; they read
  0x00230000 or 0x02230000). At 16 bpp that is pixels 2 and 3 of every group of four: vertical stripes.
- With bit 18 set as the bring-up leaves it (HW_DEBUG 0x00060000), no errors.
- **A macrun artefact, not driver behaviour.** The Mac OS 3D extension does HW_DEBUG |= 0xB (a
  read-modify-write, see [rage-mac-ati3daccel.md](rage-mac-ati3daccel.md)); macrun's fake chip reads 0,
  so the streams hold a plain write of 0x0000000B that clears bit 18. The driver itself would keep it.
  pcipoke's macrun replay now ORs the streams' HW_DEBUG writes into the bring-up's value, as the driver
  does.
- Bit 18 looks tied to the memory type: the two SGRAM boards run with it clear (the iMac's onboard IIC,
  SGRAM-256KX32 parts per the Columbus EVT schematic; the RAGE II+DVD, Hitachi SGRAMs), and this SDRAM
  board needs it set. The II+DVD was measured the same way (run 20261221-091729): 0 of 16,384 dwords wrong
  with its own HW_DEBUG 0x40 and with 0x0000000B. [?] Not tested beyond these three.

## Register facts [H]

- **Idle GUI_STAT reads 0x00800000** (II+DVD 0x00300000). Read as bits 25:16, the field the Mac OS
  driver takes its free FIFO count from, that is 0x080 against the II+DVD's 0x030 (run 20261217-163158). It
  looks like a deeper FIFO, 128 entries against 48: while phase 383 draws, the field reads 123 here and 43
  on the II+DVD, 5 below idle on both (runs 20261218-092942, 20261216-095909, and both cards again in
  20261221-091729). [?] Not yet measured by filling it.
- **DAC_CNTL after the bring-up reads 0x8701600A** (II+DVD 0x8701200A): bit 14 set. [?] What it is.
- **DST_X and DST_Y after a 2D fill or a scaler draw** keep the start position (a fill at (3, 2) leaves
  DST_X 3, DST_Y 2; Y 0 with 0x2008 rows leaves DST_Y 0). The II+DVD does the same (run 20261221-091729).
  After a 3D trapezoid, as on the II+DVD: DST_X the lead edge, DST_Y the row
  after the last.

## Coordinate and scissor fields [H]: the same as the II+DVD

pcipoke `device-tests/rage2_fields.py`, run 20261217-163158 (2D, 3D and scaler in one run), against
the II+DVD's runs 20261216-090050 and 20261216-090502:

- Register readback, masks and aliases: identical.
- All 10 DST-against-scissor comparator sweeps fit 13/13 bits signed across and 15/15 down with nothing
  wrong, as on the II+DVD.
- All 35 scissor cases draw the same pixels in all three engines (2D fill, 3D trapezoid, front-end
  scaler) as on the II+DVD; the only model that fits is 13 bits signed across, 15 down, everywhere.
- **Midway TouchMaster II's SC_LEFT_RIGHT 0x1FFF3FFF clips everything here too, scaler included.**
  This is the chip (4756h) 86Box's comments say the game's kernel attaches to; see
  [rage2dvd-86box.md](rage2dvd-86box.md), "Leads followed".
- All 44 coordinate and TRAIL_X cases draw the same pixels.
- The 3D trapezoids needed the driver's source set-up, as on the II+DVD (the suite has it).

## macrun streams replayed on the card [H]

pcipoke `device-tests/rage2_macrun.py` (HW_DEBUG byte 2 kept, see above), runs 20261217-152630,
-153725 and -153751 (one run stopped by a rig crash in `combos/op4_f1_b0_fog2`; that case ran clean on
its own and the rest was rerun). Compared with the II+DVD's run 20261210-135737 by pcipoke
`tools/rage2_macrun_compare.py` (surfaces matched by CRC; differing ones rebuilt from their crops):

- **2,522 of 2,558 cases identical** to the II+DVD, every surface. geom `edge_cases` and
  `edge_cases_tex` time out at the replay's 200 ms FIFO wait as on the II+DVD; with a 2 s wait they
  complete (no II+DVD surfaces to compare).
- **36 cases differed in that run.** Repeat runs of the groups involved (20261217-164207 and -164359;
  20261217-164949 and -165140 with `MACRUN_IDLE_EACH_DRAW=1`, an idle wait after every trapezoid) sort
  them out. None shows a drawing difference between the two chips:

  | Cases                                  | n  | What it is                                                                                                                                    |
  |----------------------------------------|----|-----------------------------------------------------------------------------------------------------------------------------------------------|
  | tex `cl5/cl6_table0/1`, chroma `cl8_*` | 6  | replay artefact: the streams' DAC_CNTL writes are dropped, so each card draws one entry, DAC_MASK AND V, of its uninitialised palette (below) |
  | tags `int145=f0f0f0f`                  | 1  | one-off: a white band in the front buffer in one run; both reruns match the II+DVD                                                            |
  | geom (16), snap (5)                    | 21 | run-to-run variation, on both chips (below)                                                                                                   |
  | texcomp `pixtype3/4_level0–3`          | 8  | the same palette artefact, plus the II+DVD's run-to-run dither variation (below)                                                              |

- **Run-to-run variation.** Between two runs with the same settings, about a quarter of the geom and snap
  cases differ: colour by ±1 in adjacent up/down pairs along spans, in one or two channels, and one or two
  Z pixels per case by unrelated values. Waiting for idle after every draw doesn't remove it, so it isn't
  the host's timing. The colour pattern is the diffusion dither's carry (see rage2dvd-hardware.md,
  "Dithering") slipping: it jumps at some row, a different one each run, and stays off by that much from
  there on. The II+DVD's two geom runs differ in the same way. Not to be modelled: an emulator should use the
  deterministic rule, which gives 41 of 43 geom and snap cases exactly as some run on one of the cards drew them.

- **Rerun 2026-12-18** (run 20261218-082339, the whole suite, HW_DEBUG kept): 34 cases differ, all in the
  groups above (6 palette, 16 geom, 4 snap, 8 texcomp); tags `int145` matches. geom `edge_cases` and
  `edge_cases_tex` complete (no II+DVD surfaces).

- **texcomp pixtype 3/4 and the palette cases, resolved (2026-12-18).** These streams texture CL8 (the
  driver's broken path for 32-bit pixtypes 3/4) over a Gouraud triangle, blending ZERO / INV_SRC_COLOR.
  With DAC_CNTL dropped, every texel is one entry of the uninitialised DAC palette (see "CL8 without
  DAC_CNTL bit 11"), so each card darkens the triangle by an arbitrary colour of its own. On the II+DVD,
  pcipoke `rage2_macrun.py` with `MACRUN_DAC` (runs 20261218-095051 to -095224):
  - all eight cases are one stream pair and draw byte-identical images within a boot, twice over. The
    8 different images of run 20261210-135737 differ by ±1 in one channel on about 7,500 of 23,280
    pixels: the diffusion carry variation above.
  - a black palette leaves the triangle untouched, a white one clears exactly the textured pixels
    (10,064), grey 0x80 scales them by 0.498, every channel value within 1 of the blend product.
  - as found, the textured pixels fit entry 128 (29,900 of 30,192 channel values within 1; the rest is
    V's 0x0C band at span ends). This card's image (run 20261218-082339) fits its own entry 0 the same
    way (98.8% within 1). tex cl5/cl6 and chroma cl8 follow the same path.

- **Drawn from the register writes, the same as the II+DVD (2026-12-21).** pcipoke `tools/macrun_replay.py` draws every
  stream by the rules in [rage2dvd-hardware.md](rage2dvd-hardware.md) ("The rules against the macrun streams", with source
  factors 6/7 as 4/5) and matches run 20261218-082339 as closely as the II+DVD's run: every case outside geom and snap exact,
  the CL8 colours aside; geom and snap exact in at least one of six runs on this card except the off-screen cases and
  any_040, which slip in every run.

- **Crossed trapezoid rows left of 0 and past the pitch (2026-12-21)**: drawn as on the II+DVD, all 13 cases exact,
  colour and Z (pcipoke `rage2_crossed.py`, run 20261221-160343).

- **TEX_BLEND_FCN 1 and 3, CL8 and non-square maps on minified noise (2026-12-21)**: the same rules as the II+DVD, every
  case exact (pcipoke `rage2_trilinear.py`, runs 20261221-150805, -152149 and -155358; non-square maps past their short
  side included, once the memory after the maps was known), without the II+DVD's few stray green pixels (see
  rage2dvd-hardware.md, "A flaky texture fetch on this card"). See [rage2dvd-hardware.md](rage2dvd-hardware.md),
  "Texturing: filtering and blending between levels".

## The round-1 suites [H] (2026-12-18)

The suites written for the II+DVD (see [rage2dvd-hardware.md](rage2dvd-hardware.md), sections named
below), run unchanged on this card and compared with the II+DVD's runs value by value and through each
suite's report tool. Runs: 20261218-082313 (3D registers), -082315 (S/T walk, overflow), -082319 (alpha
writes), -082324 (blending), -082333 (dithering), -082335 (fields), -091417 (texturing), -091425 (Z),
-092942 (trapezoid walk). Run 20261218-091332 of the trapezoid suite was discarded: it replayed the
stream's HW_DEBUG write as a plain write (see "HW_DEBUG bit 18"); the suite now ORs it in.

| Section (rage2dvd-hardware.md)   | On the IIC                                                                                           |
|----------------------------------|------------------------------------------------------------------------------------------------------|
| 3D registers                     | the same stored bits, masks, aliases and live readbacks (1)                                          |
| 3D registers: S/T walk, overflow | identical                                                                                            |
| Trapezoid walk                   | every pixel the same in all 47 cases; phase 383 still outlasts the 200 ms wait; faster (2)           |
| Dithering                        | identical                                                                                            |
| Alpha writes                     | the same alpha in every case (3D writes 0; ARGB4444 stalls all 14); colours differ for codes 6/7 (3) |
| Blending and fog                 | the same product table T and fog; **source factor codes 6 and 7 differ** (below)                     |
| Z per pixel                      | identical                                                                                            |
| Texturing (both sections)        | identical, except **the fixed CL8 entry without DAC_CNTL bit 11** (below)                            |
| Coordinate and scissor fields    | identical (also run 20261217-163158)                                                                 |

(1) Apart from the idle GUI_STAT field (see "Register facts"). With SCALE_3D_FCN 0 the registers that
ignore writes read whatever the last draw left, which differs between runs on either card.
(2) 12% faster, exactly the ratio of the engine clocks (74.8 against 66.8 MHz): one clock a walked pixel on both cards (see
"Clocks" above). The memory clocks' ratio is 1.24. The two cases the engine reset cuts off (phase 383 at 200 ms and the whole
stream) stop at different points, as timing would.
(3) The alpha suite's "dstalpha" cases blend with source 6, destination 7. Each card's rule below
explains all 512 ARGB8888 pixels of its own run, over destination alpha 0x00 and 0xAA alike; their alpha
is 0 as everywhere.

### Blend factor codes 6 and 7 [H]

- **ALPHA_BLEND_SRC 6 and 7 are 4 and 5 here**: a and 255 − a. ALPHA_BLEND_DST 6 and 7 are as on the
  II+DVD: a OR other, 255 − (a AND other), bitwise. With that change the II+DVD's blend model
  (rage2dvd-hardware.md, "Blending and fog") fits all 3,932,160 channel values of run 20261218-082324;
  unchanged it fits 3,778,852, and the changed rule fits the II+DVD's run no better (3,778,852).
- The images match byte for byte: on the IIC every source-6 case of rage2_blend_codes equals the
  source-4 case with the same destination code, and 7 equals 5 (16 of 16); on the II+DVD none do.
- The product T(x, f) is the same on both cards, all 65,536 entries (built from each card's
  single-term cases).
- So neither card reads destination alpha for 6/7 (the Rage Pro's DSTALPHA / INVDSTALPHA), and the
  source side differs between them.
- **No ATI driver seen uses them on this family.** ATI's 3D RAGE PRO SDK gives the Rage I and II
  factor codes 0–5 only ([rage-pro-3dcif-sdk.md](rage-pro-3dcif-sdk.md)); the Mac OS driver turns GL's
  DST_ALPHA factors into ONE / ZERO on the RAGE II family, and none of the macrun streams writes 6 or 7
  in either field ([rage-mac-suite-results.md](rage-mac-suite-results.md)). The Windows ATI3DCIF.DLL
  writes the C3D_EASRC / C3D_EADST value as it is ([rage-pro-3d-registers.md](rage-pro-3d-registers.md));
  [?] whether it refuses 6/7 on a RAGE II.
- 86Box draws both as 255 (ONE) up to ed0ff7fb6, which matches neither card; from bb969a309 bitwise on
  both sides for the whole Rage II family, the IICs included, which matches the II+DVD and not this card
  (see rage2dvd-86box.md, "86Box master a8b3f3d").
- **The aliasing holds everywhere tried** (pcipoke `device-tests/rage2_blend67.py`, run 20261218-093959,
  52 cases; `tools/rage2_blend67_report.py RUN --table 20261218-082324`). Every ARGB8888 channel value
  fits this card's rule exactly, and no other rule fits every case:
  - **Texturing (TEX_MAP_AEN)**: source 6/7 take the texel's alpha, as 4/5 do (alpha bit clear and set,
    18 cases); with the iterator's alpha instead, the rule fits none of the source 6/7 cases.
    Destination 6/7 stay bitwise, with the texel's alpha as a.
  - **Fog** (ALPHA_FOG_EN 2, the fog colour as the destination): every pair of codes 4–7 (16 cases).
  - **SCALE_3D_CNTL bit 9 cleared or bit 10 set**: no change, to 6/7 or to code 4 (10 cases).
  - **16 bpp** (ARGB1555, RGB565, no dither): source 6 draws the same pixels as 4 and 7 as 5, every
    pixel; 4 and 5 differ from each other everywhere.
- So on this card the field decodes source 6/7 as 4/5 (bit 17 ignored when bit 18 is set, on the source
  side only); the destination side keeps the bitwise codes with whichever alpha is in use. The II+DVD,
  through the same suite (run 20261218-094255), keeps the bitwise rule on both sides in every case,
  texel alpha and fog included, and its source 6/7 draw differently from 4/5 at 16 bpp (see
  rage2dvd-hardware.md, "Blending and fog").

### CL8 without DAC_CNTL bit 11 [H]

- **Every texel draws entry 0, whatever the DAC's pixel mask.** On the II+DVD the entry is DAC_MASK AND
  V, with a V that changes between boots (0xD7, then 0x53; see rage2dvd-hardware.md, "Texturing"); here V was 0 in each
  boot it was measured in, the last in run 20261221-091729 with a power-up mask of 0x82. pcipoke
  `rage2_cl8_fixed.py`, run 20261218-100206: the mask read 0x20 at power-up, and masks 0xFF, 0x5A, 0xA5
  and 0 all drew entry 0, as did every draw setting tried (Z, dither, blends, map size, ARGB1555,
  CLR_CMP_MASK). Also rage2_tex_dac's no-load, bit-8 and Windows-style cases, all five rage2_tex_cl8
  cases, and rage2_tex_macpal's draws with 0x100 or nothing (run 20261218-091417).
- Bit 10 alone gave entry 1 in run 20261218-091417, as on the II+DVD; with mask 0x5A it drew 0 on both
  cards. With bit 11 set the palette is indexed in full, the mask ignored, the same as on the II+DVD
  (4096 of 4096 pixels, whether loaded through the DAC ports or TEX_PALETTE; 229 entries in
  rage2_cl8_fixed, the same on both cards).
- The power-up palette is nearly the same in two boots (entry 0 (5, 6, 2) in 6-bit units both times;
  entry 209 differs in one bit); the II+DVD's changes between boots.

## Both cards in one boot [H] (2026-12-21)

Run 20261221-091729: this card at 01:05.0 with the II+DVD at 01:04.0, every suite except the macrun replay
(909 cases a card), compared by pcipoke `tools/compare_cards.py`. Nothing new differs: every difference is one
described above or in rage2dvd-hardware.md. Each card also matches its own runs alone in the rig: the same
pixels in every case that doesn't depend on power-up contents or on where a draw was cut off, and the same
times to idle to the 10 ms step. So a second card on the bus doesn't disturb these measurements.

The diffusion carry suite (`rage2_dither_carry.py`, run 20261221-094135) draws the same on both in all 76 cases,
byte for byte (rage2dvd-hardware.md, "Dithering"). So does the lines suite (`rage2_lines.py`, run 20261221-100709): the same
pixels in all 441 images and the same registers after every line, apart from GUI_STAT 25:16
(rage2dvd-hardware.md, "Lines and points"). The lighting and 16 bpp blending suites (`rage2_light.py`, `rage2_blend16.py`, run
20261221-111621) draw the same byte for byte in 122 of 128 cases; the other six use source factor codes 6 and 7 (below), and each card
follows its own rule there exactly. The front-end scaler suite (`rage2_scaler.py`, run 20261222-092943) draws the same byte for byte
in all 90 cases (rage2dvd-hardware.md, "The front-end scaler"), and so do colour compare, DP_MIX in 3D, colours, alpha and Z out of range, the
lines' leftovers and the scaler's CL8 and YUV sources (`rage2_compare.py` and `rage2_odds.py`, runs 20261222-105853 and -110840, 170 cases; only
the arbitrary entry of CL8 without DAC_CNTL bit 11 differs). The macrun lines (run 20261218-082339) are exact here too.

The II+DVD's hang when registers are written during a 2D fill (rage2dvd-hardware.md, "Writing registers during a 2D fill can hang the II+DVD") doesn't happen on this card
(rev 0x7A): 0 of 1,080 in run 20261222-121115. Earlier revisions, such as the iMac rev. A's, haven't been tested.

## Open

Closed for now, 2026-12-22. What is open for both cards is in [rage2dvd-hardware.md](rage2dvd-hardware.md), "Open". This card only:

- The card's own BIOS result (memory configuration, MCLK, HW_DEBUG) read back after a real POST, to
  confirm the bring-up's choice.
- What the PLL registers from 0x10 on do, other than SCLK's 0x15–0x17, and what the GUI_STAT field reads mean.
- HW_DEBUG bit 18 on other SDRAM boards (it looks like a memory-type setting, see above).
- DAC_CNTL bit 14 (set after the bring-up here, clear on the II+DVD).
- Whether ATI3DCIF.DLL passes source code 6 or 7 through on a RAGE II (where the two chips differ).
- Whether the other RAGE IICs (0x3A and the AGP parts) behave like this one.
