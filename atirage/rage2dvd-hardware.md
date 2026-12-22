# RAGE II+DVD on real hardware (pcipoke, 2026-12-10 to 2026-12-22)

What a real RAGE II+DVD PCI card showed in the pcipoke rig: board facts, power-on state, its BIOS init,
what the Mac OS driver and the 3D extension do in MAME's `imacg3` (register trace), the result of
replaying the macrun suite's RAGE IIC streams on the card, the coordinate and scissor fields of the
2D engine, the 3D engine and the front-end scaler, the 3D registers: what they keep and what a
trapezoid leaves in them, both dither modes, what 3D writes to a pixel's alpha, blending and fog, Z, which texel a pixel reads, and how
the front-end scaler scales, and colour compare. pcipoke itself lives in its own repository;
the run directories named here are under its `results/`.

Tags: **[H]** measured on the card (pcipoke run named); **[E]** the card's BIOS POST run in an x86
emulator (pcipoke `tools/mach64_bios_run.py`); **[T]** MAME `imacg3` register trace (Mac OS 9 boot,
Scrapbook 3D model); **[N]** register name recalled from atyfb / Xorg `atiregs.h`; **[?]** unconfirmed.

## The card [H]

| Item           | Value                                                                                 |
|----------------|---------------------------------------------------------------------------------------|
| PCI            | 1002:4755 rev **0x9A**, class 030000; subsystem 0000:0000 at power-on                 |
| CONFIG_CHIP_ID | 0x9A004755 (chip class 0)                                                             |
| BARs (rig)     | BAR0 16 MB memory (aperture), BAR1 256-byte I/O, BAR2 4 KB memory, ROM 128 KB         |
| BIOS           | ATI MACH64 BIOS P/N 113-40110-100, 1997/10/03, "BK3.8.1/3.048 gtgu1j.a4", 32 KB image |
| Config string  | `MACH64GUPCIMTSGU` at 0xE7 ("SG" = SGRAM: the BIOS takes the memory type from here)   |
| Memory         | 4 × Hitachi HM5283206FP10 (256K × 32 SGRAM, 10 ns) = 4 MB, two 64-bit banks           |
| Crystal        | marked "14.307Z" (the BIOS assumes 14.32 MHz)                                         |

## Register facts [H]

- **16 PLL registers.** The PLL index in CLOCK_CNTL byte 1 wraps at 16: indexes 0x10–0x1F read back as
  0x00–0x0F. The iMac IIC FCode's writes to "PLL 0x15–0x17" would hit PLL 5–7 on this chip. The PCI
  RAGE IIC has registers there (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).
- Power-on PLLs: MPLL_CNTL 0xCC, VPLL_CNTL 0xCC, PLL_REF_DIV 0x24, PLL_GEN_CNTL 0xDF, MCLK_FB_DIV 0xF6,
  PLL_VCLK_CNTL 0x04, PLL_EXT_CNTL 0x05 (MCLK post-divide 32: clocks effectively off until the BIOS runs).
- **Clocks, measured** (pcipoke `device-tests/rage2_clocks.py`, run 20261221-104133). After the BIOS's set-up engine and
  memory both run at **66.8 MHz**. The crystal is 14.32 MHz, by counting CRTC frames for 10 s (0.04% above 14.318, about
  what that method can tell), and the engine walks 66.80 million scissored pixels a second: one a clock.
- **GEN_TEST_CNTL bit 3 reads 1** at power-on and after writing 0 (read-only on this card).
- DAC_CNTL bits 26:24 read 0x7 whatever is written (written 0x80…, reads 0x87…) [?: DAC type].
- CRTC_INT_CNTL reads 0x50 after writing 0 once the CRTC runs: status bits.
- CONFIG_STAT0 straps read 0x17 (memory type bits 7, unnamed); the BIOS overwrites the type.
- Registers read the same through the I/O BAR and through the aperture at BAR0 + 0x7FFC00.
- **Engine addresses wrap.** A blit whose start address was exactly 0x800000 (RenderEnd's copy to Y 6550,
  X 256 of a 640-px 16 bpp surface at 0x1000) landed at 0x000000 (run 20261210-135032). Wrapping at 4 MB
  and at 8 MB give the same result here.
- FIFO pacing per atyfb (wait until FIFO_STAT bits 15:8 are clear, then up to 8 writes) never
  overflowed in 2,561 cases.

## The BIOS POST [E], confirmed on the card [H]

Run in Unicorn from C000:0003 with the card's power-on register values; 10.4 M instructions, 592
register writes. Replayed on the card (pcipoke `_boot.py`), every PLL and core register reads back as
the emulator left it, MCLK 66.82 MHz (run 20261210-133053).

| Item                                 | RAGE II+DVD BIOS          | iMac RAGE IIC FCode    |
|--------------------------------------|---------------------------|------------------------|
| PLL_REF_DIV / MCLK_FB_DIV            | 0x21 / 0x9A               | 0x1F / 0xB5            |
| MCLK_FB_DIV's clock, / 2             | 66.8 MHz                  | 83.6 MHz               |
| MPLL_CNTL / VPLL_CNTL / PLL_GEN_CNTL | 0xAD / 0xD5 / 0x54 → 0x14 | 0xCD / 0xD5 / 0x64     |
| BUS_CNTL                             | 0x7B330040 → 0x73330040   | 0x6B33A040             |
| MEM_CNTL (4 MB)                      | 0x104211B7                | 0x006211B3 + size code |
| EXT_MEM_CNTL                         | 0x05010001 (bit 29 clear) | 0xA5004C01             |
| MEM_ADDR_CONFIG                      | 0x31                      | 0                      |
| CONFIG_STAT0 (final)                 | 0x15 (SGRAM)              | 0x1D                   |
| MEM_BUF_CNTL                         | 0x8A100000                | —                      |
| GEN_TEST_CNTL (final)                | 0 (engine left off)       | 0                      |

- Same DLL calibration (PLL 0x0C: 0xA6, 0xE6, wait, 0xA6) and SGRAM mode set (EXT_MEM_CNTL byte 0:
  | 2, | 8, | 0xC, wait, back) as the iMac FCode. |
- Memory sizing uses the VGA window (MEM_VGA_WP_SEL/RP_SEL paging), trying MEM_CNTL size codes 0xB, 9, 7,
  3, 1 (8, 6, 4, 2, 1 MB) and, for each, EXT_MEM_CNTL byte 3 = 0x05 then 0x25 (bit 29). On the card, 4 MB
  passes with **bit 29 clear**.
- Real waits: about 30 ms after the PLLs, about 10 ms after the DLL and the SGRAM mode set.
- The BIOS also writes the subsystem ID through config 0x4C (→ 1002:4755).

## What the Mac OS driver and the 3D extension do [T]

From a MAME `imacg3` trace (atirage register accesses, `atirage-trace.patch` in the MAME checkout's
"Claude outputs", not for upstream): Mac OS 9 boot, Scrapbook 3D model at 64.006–64.093 s (about 2,300
trapezoids).

- Open Firmware's init at 6.06 s matches `imac-rom-rage-iic-init.md` exactly.
- **Driver engine bring-up (44.17 s):** GEN_TEST_CNTL 0x80 → 0x180 (reset: bit 8 off, on), GUI_STAT ← 0,
  FIFO_STAT ← 0, BUS_CNTL |= 0x00800000 (HOST_ERR_ACK [N]), SRC_CNTL ← 0, then SRC/DST_OFF_PITCH,
  SC_LEFT_RIGHT/TOP_BOTTOM, DP_WRITE_MASK 0xFFFFFFFF, DP_CHAIN_MASK (0x4210 at 16 bpp, 0x8080 at 32 bpp),
  DP_PIX_WIDTH, CLR_CMP_CNTL 0.
- **The 3D extension saves and restores the 2D state.** Before drawing it reads about 15 engine registers
  (pitches, pixel width, scissors, write mask, mix, source, colour compare, trajectory), writes its own,
  draws, then writes the desktop's back. What it inherits: the engine enabled, DP_CHAIN_MASK, PAT_*,
  HOST_CNTL.
- The extension writes HW_DEBUG ← 0x0B when it loads, as in macrun.
- **macrun artefacts:** the extension read-modify-writes DAC_CNTL, CONFIG_STAT0 and HW_DEBUG. macrun's
  fake chip read them as 0, so its streams write DAC_CNTL 0x100/0xD00, CONFIG_STAT0 0x04/0x24 and HW_DEBUG
  0x0000000B (which breaks a PCI RAGE IIC with SDRAM, see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)); on MAME DAC_CNTL
  stays 0x80010102. Replaying those values on a card could change its memory type. What the driver
  really does to them is in [rage-mac-suite-results.md](rage-mac-suite-results.md), "Palettes": bits ORed in
  and put back, DAC_CNTL bits 8, 10, 11 kept set while textured triangles draw.
- macrun's allocator starts at 3 MB of an 8 MB fake VRAM and never frees: back buffers, Z and textures
  sit between 3 and 4.4 MB.
- RenderEnd's copy targets Y 6550, X 256 (macrun's fake window position, an open gap in its model).

## macrun streams replayed on the card [H]

pcipoke `device-tests/rage2_macrun.py`, data from `tools/macrun_to_pcipoke.py` (RAGE IIC, code 0x206,
2,560 cases + a canary fill). Writes below 0x100 other than HW_DEBUG dropped (the streams' HW_DEBUG write
is macrun's view of the driver's HW_DEBUG |= 0xB, read as 0: a plain 0x0000000B, harmless on this
SGRAM card, OR'd in since 2026-12-17, see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)); VRAM offsets from 3 MB
moved down by 2 MB; each case resets the engine, clears VRAM 0–3 MB with an engine fill, zeroes the 3D
registers, applies the driver's inherited state, replays, waits idle and reads back every surface.

- Full run 20261210-135737: **2,559 of 2,561 cases complete**, all drawing; no FIFO overflow. Results:
  per-surface CRC, pixel count, bounding box and crop, logged only (not judged).
  That run's logs are in [rageiidvd-results/](rageiidvd-results/): `results.jsonl`, `summary.json` and
  `failures.jsonl`. The crops (zlib-compressed raw pixels, one file per surface, named
  `macrun_<group>_<case>_<offset>_<x>_<y>_<w>x<h>_<bytes per pixel>.zlib`) are too large for the
  repository and are not included.
- **Not every case repeats exactly.** geom run 20261210-135032 and this run disagree on 11 of 70 cases
  (back buffer and Z); on a PCI RAGE IIC the same happens between identical runs, even with an idle wait
  after every draw: ±1 colour from the diffusion carry starting off 0 on some spans, and a Z pixel or two
  (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)). The deterministic rule in "Dithering" is the one
  to emulate.
- **No engine stall after all.** geom `edge_cases` and `edge_cases_tex` timed out on one triangle that
  takes about 0.98 s to draw (see "Trapezoid walk"): the replay's 200 ms FIFO wait gave up and reset the
  engine. A PCI RAGE IIC times out on the same two cases (see
  [rage2c-pci-hardware.md](rage2c-pci-hardware.md), which also compares its replay with this card's).
- **Every case can now be drawn from its register writes, pixel for pixel** (2026-12-21; see "The rules against
  the macrun streams" below). A slip starts with a single pixel: one Z value differs, and the carry jumps there.

## Coordinate and scissor fields [H]

pcipoke `device-tests/rage2_fields.py`, runs 20261216-090050 and 20261216-090502 (the 3D part rerun
after a set-up fix, below); `tools/rage2_fields_report.py RUN` turns a run into tables. Each engine draws
one small rectangle into a cleared ARGB1555 surface (pitch 64 pixels, at 2 MB), read back with 20 rows
either side; registers are read back after writes that can't draw (write mask 0, ROP D, 3D off).

The fields are the VT/3D RAGE guide's (RRG-G02700) and the RAGE PRO and Derivatives guide's
(PRG-215R3): X and the horizontal scissors 13-bit signed, Y and the vertical ones 15-bit signed. The
RAGE LT PRO guide's 14 bits across (RRG-G03300) don't apply to this chip.

| Register (offset)                      | Fields as written                                 | Reads back     |
|----------------------------------------|---------------------------------------------------|----------------|
| DST_X (0x104)                          | 12:0, signed                                      | 12:0           |
| DST_Y (0x108)                          | 14:0, signed                                      | 14:0           |
| DST_Y_X (0x10C), DST_Y_X_ALIAS (0x134) | X 28:16, Y 14:0                                   | 0              |
| DST_X_Y (0x2E8)                        | X 15:0, Y 31:16 (the same two registers)          | 0              |
| DST_HEIGHT_WIDTH (0x118)               | width 28:16 (13 bits), height 14:0; starts a fill | 0              |
| DST_X_WIDTH (0x11C)                    | not written here                                  | 0              |
| DST_WIDTH_HEIGHT (0x2EC)               | width 15:0, height 31:16; starts a fill           | 0              |
| SC_LEFT (0x2A0), SC_RIGHT (0x2A4)      | 12:0, signed                                      | 12:0           |
| SC_LEFT_RIGHT (0x2A8)                  | left 12:0, right 28:16                            | 0              |
| SC_TOP (0x2AC), SC_BOTTOM (0x2B0)      | 14:0, signed                                      | 14:0           |
| SC_TOP_BOTTOM (0x2B4)                  | top 14:0, bottom 30:16                            | 0              |
| DST_BRES_LNTH (0x120)                  | length 14:0; 3D: TRAIL_X 28:16 signed if bit 31   | 30:16 and 14:0 |

- **The packed registers are write-only**: every one above reads 0, whatever was written; their
  halves (DST_X, DST_Y, SC_LEFT ...) read back their fields' bits, unsigned.
- **DST_BRES_LNTH** reads back bits 30:16 and 14:0 (bit 31 isn't kept; bit 15, DRAW_TRAP, wasn't
  written in the readback). LEAD_BRES_LNTH (0x144) reads the same value. DST_WIDTH (0x110) reads its
  bits 14:0 and DST_HEIGHT (0x114) its bits 30:16. After a trapezoid it holds TRAIL_X in 30:16 (the
  value the trapezoid used: a write with bit 31 clear doesn't change it) and the row count in 14:0.
- **Scissoring is the same in all three engines** (2D fill, 3D trapezoid, front-end scaler): a pixel
  is drawn if SC_LEFT <= x <= SC_RIGHT and SC_TOP <= y <= SC_BOTTOM, as 13- and 15-bit signed
  values. SC_RIGHT 0x0FFF draws, 0x1000 (−4096), 0x1FFF (−1) and 0x3FFF (−1) clip everything,
  0x2000 (0) lets column 0 through; SC_LEFT 0x1008 (−4088) clips nothing; SC_BOTTOM 0x3FFF draws,
  0x4000 (−16384) and 0x7FFF (−1) clip everything. Bits above a field are ignored (SC_RIGHT 0x8000 is 0).
- **TouchMaster II's SC_LEFT_RIGHT 0x1FFF3FFF** (left −1, right −1) clips everything, scaler included.
- **A PCI RAGE IIC (4756h rev 0x7A) measures the same** in every case of this section: readback,
  comparator sweeps, scissors in all three engines (TouchMaster II's value included) and coordinates
  (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).
- **Nothing else clips.** A pixel's address is base + (y × pitch + x) × bytes per pixel with x and y
  signed: X below 0 lands at the end of the row above, X past the pitch at the start of the next row,
  rows above 0 before the surface, and addresses wrap through VRAM. The same in all three engines.
- **Coordinates wrap at their widths**: X 0x2005 and 0x4005 draw at 5, X 0x1FFB is −5; Y 0x8005
  draws on row 5, Y 0x7FFB is −5.
- **Sizes**: a fill's width is 13 bits (0x2008 draws 8 columns, 2D and scaler), its height 15 bits
  (0x2008 and 0x4008 rows both run on until the scissor); a trapezoid's length is 15 bits.
- **GUI_STAT bits 8–11** are DST_X < SC_LEFT, DST_X > SC_RIGHT, DST_Y < SC_TOP and DST_Y >
  SC_BOTTOM, compared continuously at the same widths: writing DST_Y_X or a scissor changes them, no
  draw needed (byte 0x339 bits 0–3 in a byte read). All 2,646 cells of ten DST-against-scissor sweeps
  (packed and single registers, DST_Y_X_ALIAS, DST_X_Y) fit 13/13 bits across and 15/15 down
  exactly. After a draw they show where DST ended (a 16-row trapezoid ending at row 16 under a 0..15
  scissor sets bit 11). Idle, GUI_STAT reads 0x00300000: bits 21:16 hold 0x30, 48 free FIFO entries.
- **DST_X_Y (0x2E8) and DST_WIDTH_HEIGHT (0x2EC) exist** on this chip: DST_X_Y = 0x00020003 then
  DST_WIDTH_HEIGHT = 0x00020004 fills 4 × 2 at (3, 2).

Trapezoids (3D, both edges vertical: ERR −1, INC 0):

- **They need the driver's source set-up.** With SRC_CNTL 0 and SRC_WIDTH1/HEIGHT1/WIDTH2/HEIGHT2
  (0x190/0x194/0x1A8/0x1AC) 0, every trapezoid stalled before its first row (GUI_STAT 0x300001,
  DST_BRES_LNTH as written; an engine reset clears it). With the Mac driver's SRC_CNTL 0x1024 and the
  four sizes 1 they draw. Either one alone is enough (see "Trapezoid walk").
- **A left-to-right fill draws [lead, trail)**: TRAIL_X 0x3F draws columns 0..62.
- **TRAIL_X** is DST_BRES_LNTH 28:16, 13-bit signed, loaded when bit 31 is set; bits 30:29 are
  ignored (0x2010 and 0x4010 draw to 16). With bit 31 clear the previous TRAIL_X is kept.
- **Crossed edges aren't skipped.** Lead 0 with TRAIL_X −16, −4080 or −4096, filling left to right,
  fills the whole scissor (0..63): the row runs right from the lead until X, wrapping at 13 bits,
  reaches the trail; lead = trail draws nothing (see "Trapezoid walk"). **The wrapped part is drawn like any other
  pixel**: with the scissor reaching left of 0, a pixel at X −n is written at the row's start address − n pixels (the end
  of the row above), Z at the same place in the Z buffer, and one past the pitch in the row below. There is no clamp at 0
  and no stop at the pitch, only the scissor: TRAIL_X −16 with the scissor at −64 draws −64..−17 too, and with the scissor
  at −4096..4095 a row draws all 8,176 pixels but [trail, lead), rows before and after its own. Colour and Z step, and
  the dither carry runs, through the whole wrapped part, in both fill directions and with lead and trail both negative
  (pcipoke `rage2_crossed.py`, run 20261221-160343: all 13 cases exact against the register-level renderer, colour and Z,
  on both cards).
- **After a 2D fill or a scaler draw** DST_X and DST_Y keep the start position, and DST_WIDTH and DST_HEIGHT
  the size (a fill at (5, 2) of 4 × 1 leaves 5, 2, 4, 1; 0x2008 rows from Y 0 leave DST_Y 0), as on the PCI
  RAGE IIC: the same values in all 93 cases (run 20261221-091729).
- **After a 3D trapezoid** DST_X is the lead edge and DST_Y the row after the last, rows cut by the scissor
  included (Y 0 with 0x4008 rows leaves DST_Y 0x4008).
- Aside: the macrun driver's Gouraud starts RED_START 0xFF0000, GREEN_START 0x7F8000, BLUE_START
  0x3FC000 drew 0x7DE7..0x7E08 (red 31, green 15–16, blue 7–8, dithered): 255, 127.5 and 63.75 in one
  fixed-point format with the integer at 23:16, not white.

The front-end scaler, programmed after 86Box's model, draws: SCALE_3D_CNTL 0x40 (SCALE_3D_FCN 1),
DP_SRC 0x500, DP_PIX_WIDTH 0x30030303 (ARGB1555 source and destination), SCALE_OFF 0x1C0, SCALE_WIDTH
0x1DC, SCALE_HEIGHT 0x1E0, started by a DST_HEIGHT_WIDTH write. [?] The suite writes the pitch to both
0x1EC and 0x350 and the increments to both 0x1F0/0x1F4 and 0x3C0/0x3CC (tiny, over a white source).
Those are the same registers at two addresses ("3D registers"). What it draws: "The front-end scaler".

## 3D registers [H]

pcipoke `device-tests/rage2_3d_regs.py`, run 20261216-093741; `tools/rage2_3d_regs_report.py RUN` turns a
run into tables.

**Readback.** Each register written with all ones, 0xAAAAAAAA, 0x55555555 and 0, every register read
after each write. Each reads back its kept bits as written (no sign extension); the four patterns agree
with one mask everywhere.

| Registers                                    | Bits kept                                               |
|----------------------------------------------|---------------------------------------------------------|
| DST_BRES_ERR/INC/DEC, TRAIL_BRES_ERR/INC/DEC | 17:0                                                    |
| DST_CNTL                                     | 15:0 and 17 (bit 16 isn't kept)                         |
| Z_OFF_PITCH                                  | 31:22, 19:0                                             |
| Z_CNTL                                       | 8, 6:4, 2:0 (0x177)                                     |
| TEX_0_OFF..TEX_10_OFF (0x1C0..0x1E8)         | 22:0                                                    |
| S_/T_X_INC2, S_/T_Y_INC2, S_/T_XY_INC2       | 26:0                                                    |
| S_/T_XINC_START, S_/T_Y_INC                  | 27:0                                                    |
| S_START, T_START                             | 25:5                                                    |
| TEX_SIZE_PITCH                               | 11:0                                                    |
| RED/GREEN/BLUE/ALPHA _START, _X_INC, _Y_INC  | 24:4                                                    |
| Z_START, Z_X_INC, Z_Y_INC                    | 28:0                                                    |
| SCALE_PITCH, SCALE_X_INC, SCALE_Y_INC        | as S_Y_INC, RED_X_INC, GREEN_X_INC (the same registers) |
| SCALE_VACC                                   | 24:4                                                    |
| SCALE_3D_CNTL                                | 31:0                                                    |

- **Three registers have two addresses**: SCALE_PITCH (0x1EC) is S_Y_INC (0x350), SCALE_X_INC (0x1F0)
  is RED_X_INC (0x3C0), SCALE_Y_INC (0x1F4) is GREEN_X_INC (0x3CC). No other register changed with
  any write.
- **With SCALE_3D_FCN 0 the accumulators ignore writes**: RED/GREEN/BLUE/ALPHA/Z_START, S_START,
  T_START, S_/T_XINC_START, S_/T_Y_INC (so SCALE_PITCH too) and SCALE_VACC keep what earlier draws
  left in them. Increments, the second-order terms, texture offsets and edge terms take writes either
  way. So SCALE_3D_CNTL has to be set before the starts are written.

**Live registers after a trapezoid.** 22 shaded trapezoids (SCALE_3D_CNTL 0x2902C5, the driver's) with
chosen edge terms and interpolators, every register read before the start write and after the
trapezoid; the trailing edge vertical unless stated.

- **The edges** walk like this in all 22 (vertical, ½ and 2 pixels a row, the 45° tie with BRES_SIGN
  on and off, the lead going left, rows going up, a positive starting error, a sloped trail):
  - before the first row, an edge whose DEC is negative steps while its error is > 0 (>= 0 without
    its BRES_SIGN), adding DEC each step, without INC;
  - each row is drawn, then each edge adds INC and steps while its error is > 0 (>= 0 without
    BRES_SIGN), adding DEC;
  - afterwards DST_X and DST_BRES_ERR hold the lead edge and its error, DST_BRES_LNTH 30:16 and
    TRAIL_BRES_ERR the trailing edge, DST_Y the row after the last; INC and DEC are unchanged.

  The pixel counts agree: steps before the first row move the first span.
- **Colour, alpha and Z** end at start + rows × Y_INC + lead steps × X_INC, in all 22: one X_INC for
  every lead step, before the first row included, whichever way the lead moves. The registers wrap
  within their fields (RED_START 0xFF0000 plus 3 × 0x100000 reads 0x12F0000).
- **Drawn colours and Z are clamped, not wrapped** (run 20261216-094503, `rage2_3d_st.py`
  rage2_3d_overflow, down the rows and along a span with X_INC per pixel):
  - below 0 draws 0: a red going 4, 0, −4, a blue going down by 1 a pixel past 0;
  - past the top draws the top: a red 240 rising by 1 a pixel holds 31 (ARGB1555) from 255 on; a red
    of 300 (0x12C0000) falling by 8 a pixel draws 31 until it passes 255, then falls smoothly; green
    0x1000000 (256) draws 31; reds of 271 and 287 (0x10F0000, 0x11F0000) draw 31;
  - but 0x1FF0000 (blue −1) draws 0. The boundary is halfway (run 20261222-095820, every value): with bit 24 set, 0x100 to
    0x17F are too big and draw 255, 0x180 to 0x1FF are negative and draw 0. The same for alpha, and for Z's integer: 0x10000
    to 0x17FFF write 0xFFFF, 0x18000 to 0x1FFFF write 0.
  - Z (the Z buffer on, always passing): 65520 rising by 1 a pixel writes 0xFFFF from 65535 on; 4
    falling by 1 writes 0 from 0 on; 65530 rising by 4 a row writes 0xFFFA, 0xFFFE, 0xFFFF.
- **S and T only walk properly when texturing.** With SCALE_3D_FCN 2 (texture) every S/T register
  steps as a second-order interpolator, in all six lead patterns: each row S_START += S_Y_INC, S_Y_INC +=
  S_Y_INC2, S_XINC_START += S_XY_INC2; then for each lead step S_START += S_XINC_START, S_XINC_START +=
  S_X_INC2, S_Y_INC += S_XY_INC2; T the same (run 20261216-094503, one S/T register set at a time).
  With SCALE_3D_FCN 3 (shading), where nothing uses them:
  - S_START, S_XINC_START and S_Y_INC never change;
  - T steps as above for a row without lead steps and for a row whose lead steps left;
  - in a row whose lead steps right once, T_START adds T_XINC_START *instead of* T_Y_INC, and gets the
    row's second-order updates (T_Y_INC += T_Y_INC2, T_XINC_START += T_XY_INC2) but no X step's;
  - in a row whose lead steps right twice (or two steps before the first row), T gets the row's step
    and one X step, not two.

  That explains the run 20261216-093741 numbers: a single right step after row k there left T_START
  short of a plain Y walk by T_Y_INC − T_XINC_START, which with the values written was
  0x10000 − (k − 1) × 0x100. [?] Three or more right steps in a row.
- Aside: GUI_STAT reads 0x00300000 idle throughout.
- A PCI RAGE IIC (4756h rev 0x7A) measures the same in every case of this section (see
  [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).

## Trapezoid walk [H]

pcipoke `device-tests/rage2_stall.py`, runs 20261216-095323 and 20261216-095909;
`tools/rage2_stall_report.py RUN`. GUI_STAT sampled by the agent itself for those runs' timings.
(Times corrected 2026-12-21: the agent's 10 ms sleeps take 12 ms, so everything timed that way stood here 20% too
short.) The time a pixel is from `device-tests/rage2_clocks.py`, run 20261221-104133.

- **macrun's "stall" is a long draw.** geom `edge_cases` triangle phase at stream index 383 (an
  triangle from (−4000, −3000), two trapezoids of 3,100 and 5,900 rows, drawing every row read back,
  90..309) went idle after about 0.98 s. Replayed alone with a 300 ms timeout it
  looked stuck (GUI_STAT 0x300101: busy, the walker's X left of the scissor); no other phase took long.
- **The engine walks every pixel of every row**, inside the scissor or not, X wrapping at 13 bits, at **one engine clock a
  pixel** untextured without Z: 15.0 ns here (66.8 MHz), 13.4 ns on the PCI RAGE IIC (74.8 MHz). Rows of 8,191 pixels, all
  outside the scissor, 8,000 to 32,000 of them:

| Card          | Million pixels a second | ns a pixel | Pixels an engine clock |
|---------------|-------------------------|------------|------------------------|
| RAGE II+DVD   | 66.80                   | 14.97      | 0.999                  |
| RAGE IIC PCI  | 74.81                   | 13.37      | 0.999                  |

- **With Z on about two clocks.** Phase 383 walks about 32.6 million pixels by the rule below, nearly all of them outside the
  scissor, with Z_CNTL 0x111. That is 0.49 s at one clock a pixel; it took twice that on both cards. Other modes: see
  "Time a pixel, by mode".
- **Edge errors are 18-bit and wrap.** Phase 383's edge terms are ±144,000 (lead DEC −0x23280, trail
  INC 0x23280), outside the 18-bit range: the registers keep 0x1CD80 and 0x23280. Walking with ERR +=
  INC and ERR += DEC taken modulo 2^18 (signed compares) reproduces the card's end state exactly
  (DST_X 0x944, DST_BRES_ERR 0x336E0, TRAIL_BRES_ERR 0x3E0C1, DST_Y 6000); in effect the driver's
  out-of-range terms still work because the sums wrap back.
- **The walk rule** ("3D registers", Live) holds over 200 rows: the 45-degree triangle from (100, 100)
  to a trail at X 300 (stream index 410) and 16 variants (row counts 1 to 201, BRES_SIGN or
  TRAIL_BRES_SIGN clear, a 44-degree lead, lead ERR −1, trail INC 1, trail ERR +1600, trail X 299 and
  301, Z off) draw exactly the spans [lead, trail) the rule gives, row for row.
- **Edges that meet and cross** (45-degree lead from X 8 to a vertical trail at X 40): the row where
  lead = trail draws nothing; each row after it draws everything but [trail, lead) (the span from the
  lead rightwards, wrapping at 13 bits, to the trail), cut by the scissor.
- **lead = trail** from the start: nothing drawn, every row.
- **Set-up:** SRC_CNTL 0x1024 with the source sizes 0, or SRC_CNTL 0 with the sizes 1, each draws; with
  neither the trapezoid never starts (fields section).
- A PCI RAGE IIC (4756h rev 0x7A) draws the same pixels in every case of this section, 12% faster, as
  its engine clock is (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).

## Time a pixel, by mode [H]

pcipoke `device-tests/rage2_time.py`, run 20261221-105007, 82 cases on each card; `tools/rage2_time_report.py RUN -v`. Engine
clocks a walked pixel (66.8 MHz here, 74.8 MHz on the PCI RAGE IIC), spans of 512 pixels, ARGB1555 unless a line says
otherwise, 256 × 256 textures of ARGB1555 noise. Good to about 2%. The CRTC fetched nothing meanwhile, so these are the
engine's best times.

Untextured:

| Mode                            | II+DVD, clocks | IIC PCI, clocks | II+DVD, ns | IIC PCI, ns |
|---------------------------------|----------------|-----------------|------------|-------------|
| shaded, 16 bpp, any dither mode | 1.15           | 1.01            | 17         | 13          |
| shaded, 32 bpp                  | 1.31           | 1.03            | 20         | 14          |
| fog                             | 1.15           | 1.01            | 17         | 13          |
| alpha blend, 16 bpp             | 1.33           | 1.15            | 20         | 15          |
| alpha blend, 32 bpp             | 2.05           | 2.30            | 31         | 31          |
| Z test, pass                    | 2.29           | 2.01            | 34         | 27          |
| Z test, fail                    | 2.04           | 2.02            | 30         | 27          |
| Z test and write, pass          | 2.59           | 2.33            | 39         | 31          |
| Z test and write, fail          | 1.99           | 2.01            | 30         | 27          |
| Z test, pass, alpha blend       | 2.52           | 2.22            | 38         | 30          |
| Z test and write, pass, 32 bpp  | 2.84           | 2.37            | 43         | 32          |

Textured, no Z unless a line says so:

| Mode                                           | II+DVD, clocks | IIC PCI, clocks | II+DVD, ns | IIC PCI, ns |
|------------------------------------------------|----------------|-----------------|------------|-------------|
| point, magnified 4 times                       | 2.58           | 2.21            | 39         | 30          |
| point, 1 texel a pixel                         | 3.16           | 2.73            | 47         | 36          |
| point, 4 texels a pixel, no mip maps           | 4.04           | 3.07            | 60         | 41          |
| point, 4 texels a pixel, mip maps              | 3.18           | 2.69            | 48         | 36          |
| point, 1 texel a pixel, down the map's columns | 4.70           | 5.74            | 70         | 77          |
| point, 4 texels a pixel, down the columns      | 10.81          | 8.77            | 162        | 117         |
| point, CL8 texels                              | 3.62           | 3.15            | 54         | 42          |
| point, 32-bit texels                           | 3.76           | 3.18            | 56         | 43          |
| point, all texels masked                       | 2.65           | 2.13            | 40         | 28          |
| point, alpha blend                             | 3.73           | 3.16            | 56         | 42          |
| bilinear, 0.75 texel a pixel                   | 6.46           | 5.96            | 97         | 80          |
| bilinear, 0.75, down the columns               | 8.48           | 8.45            | 127        | 113         |
| bilinear, 0.75, 32-bit texels                  | 8.31           | 7.95            | 124        | 106         |
| bilinear, 4 texels a pixel, no mip maps        | 12.36          | 10.73           | 185        | 143         |
| bilinear, 4 texels a pixel, mip maps           | 6.25           | 5.33            | 94         | 71          |
| two levels, nearest texels (FCN 1), 3 texels   | 5.42           | 4.61            | 81         | 62          |
| one trilinear pass (FCN 3), 3 texels           | 7.05           | 5.71            | 105        | 76          |
| Mac driver: point, Z test and write            | 4.57           | 3.92            | 68         | 52          |
| Mac driver: point, Z fail                      | 3.45           | 2.66            | 52         | 36          |
| Mac driver: bilinear, Z test and write         | 7.39           | 6.55            | 111        | 87          |
| Mac driver: bilinear, blend, Z test            | 7.80           | 7.74            | 117        | 103         |

Outside the scissor (rows of 8,191 pixels):

| Mode                          | II+DVD, clocks | IIC PCI, clocks | II+DVD, ns | IIC PCI, ns |
|-------------------------------|----------------|-----------------|------------|-------------|
| shaded                        | 1.00           | 0.99            | 15         | 13          |
| Z test, with or without write | 2.05           | 2.05            | 31         | 27          |
| alpha blend                   | 1.19           | 1.01            | 18         | 13          |
| point                         | 2.69           | 2.10            | 40         | 28          |
| bilinear                      | 5.87           | 5.68            | 88         | 76          |
| Mac driver: bilinear, Z       | 6.89           | 6.34            | 103        | 85          |

2D engine:

| Mode         | II+DVD, clocks | IIC PCI, clocks | II+DVD, ns | IIC PCI, ns |
|--------------|----------------|-----------------|------------|-------------|
| fill, 16 bpp | 0.58           | 0.50            | 9          | 7           |
| fill, 32 bpp | 1.15           | 1.00            | 17         | 13          |
| copy, 16 bpp | 0.93           | 1.08            | 14         | 14          |
| copy, 32 bpp | 1.80           | 2.09            | 27         | 28          |

- **Z costs a second clock for every pixel**, whether it passes, fails or lies outside the scissor, function NEVER included. A
  write costs more only where the pixel passes: about 0.3 clocks untextured, 1.2 to 1.4 under a point-sampled texture.
- **A texture costs its fetch for every pixel** too: about 2.1 clocks (IIC) or 2.6 (II+DVD) point sampled, outside the scissor or with every
  texel masked, and 5.7 to 5.9 bilinear outside the scissor. Under a point-sampled texture a failed Z test costs little or nothing extra.
- **Texture access decides the rest.** Point sampled, walking down the map's columns costs 1.5 to 2.9 times as much as along its
  rows; bilinear, 1.3 to 1.4 times. Minifying 4 times without mip maps is the slowest: 9 to 11 clocks down the columns, 11 to 12
  bilinear. With mip maps it costs no more than one texel a pixel. CL8 texels are slower than 16-bit ones.
- **Dithering is free**, in any mode, and so is fog, which reads no destination. Blending is cheap at 16 bpp and costs a clock or so
  at 32 bpp.
- **The II+DVD needs about 15% more clocks** wherever pixels reach memory: engine and memory share one clock there, while the
  IIC's memory runs faster than its engine. In time the IIC is about 1.3 times as fast in most modes, but no
  faster in 2D copies, 32 bpp blends and point-sampled columns.

**Narrow spans.** Clocks a row, II+DVD / IIC (single timings here vary by up to 15%); a row that draws nothing (lead = trail) takes 3:

| Pixels a row                        | 1       | 2       | 4       | 8       | 16      | 64        |
|-------------------------------------|---------|---------|---------|---------|---------|-----------|
| shaded                              | 5 / 8   | 6 / 8   | 7 / 8   | 11 / 11 | 20 / 19 | 72 / 67   |
| shaded, Z test and write            | 21 / 26 | 20 / 25 | 23 / 28 | 29 / 35 | 44 / 48 | 166 / 153 |
| Mac driver: point, Z test and write | 30 / 36 | 31 / 35 | 32 / 36 | 42 / 49 | 73 / 79 | 277 / 266 |

A row costs a fixed part and its pixels, but no less than a floor: max(floor, a + b × pixels). From the 16 and 64 pixel rows, b is
1.1 / 1.0 shaded, 2.6 / 2.2 with Z and 4.2 / 3.9 for the Mac driver's textured mode, a is 3 / 3, 3 / 13 and 6 / 17, and the floor
is about 5 / 8, 20 / 25 and 30 / 35. That predicts the 512-pixel rows to 7%. So in small triangles with Z the rows cost more than the pixels.

**Simplified, for holding a game to the card's speed** (a proposal, not a measurement). Engine clocks for a walked pixel, scissored or
not, plus a cost for each row:

| Pixel                               | Clocks a pixel | Clocks a row        |
|-------------------------------------|----------------|---------------------|
| untextured, no Z                    | 1              | + 3, at least 8     |
| untextured, Z on                    | 2              | + 15, at least 25   |
| point sampled                       | 3              | + 15, at least 33   |
| bilinear, or two levels blended     | 6              | + 15, at least 33   |
| textured, Z written (Z test passed) | + 1            |                     |
| textured, alpha blended             | + 1            |                     |

This gives the Mac driver's textured Z modes to 12% on both cards, and over 80% of the measured drawn modes and row widths to 25%.
It's far too low for textures read down their columns or minified without mip maps, and for blending at 32 bpp.

## Lines and points [H]

A write of DST_BRES_LNTH with bit 15 (DRAW_TRAP) and bit 31 clear draws a line from DST_Y_X. pcipoke
`device-tests/rage2_lines.py`, run 20261221-100709: 441 images, the 3D engine with colours or a texture and the 2D engine,
all eight octants. The rules below give every pixel, and the position, error and interpolators read back after every
line drawn on its own. `tools/rage2_lines_report.py RUN`.

The Mac OS 3D driver draws RAVE points and lines, and DrawVGouraud/DrawVTexture modes 0 to 2, this way (see
[rage-mac-suite-results.md](rage-mac-suite-results.md), "Primitives"). Its shaded cases in the macrun replay (points,
lines_w1, vgouraud_mode0 to 2; run 20261210-135737) are exact too: 1,257 pixels, position, colour and dither.

**The walk.** DST_CNTL bit 2 makes Y the major axis, bits 0 and 1 are the directions, and the error is 18 bits
signed. The two engines use DST_BRES_DEC differently:

| When                                  | 2D engine (SCALE_3D_FCN 0)   | 3D engine (SCALE_3D_FCN 2 and 3)      |
|---------------------------------------|------------------------------|---------------------------------------|
| before the first pixel                | nothing                      | add INC                               |
| after a pixel, error above 0          | step both axes, add DEC      | step both axes, add DEC, then add INC |
| after a pixel, error not above 0      | step the major axis, add INC | step the major axis, add INC          |

- So an ordinary line needs ERR = 2 minor − major and DEC = 2 minor − 2 major in the 2D engine, but ERR = −major and
  DEC = −2 major in the 3D engine; INC is 2 minor in both. The 3D values draw too shallow a line in the 2D engine.
- **An error of exactly 0** steps the minor axis while DST_BRES_SIGN is clear and doesn't while it is set, in every
  octant and both engines.
- **3D, error still above 0 after DEC** (or 0 with DST_BRES_SIGN clear, run 20261222-095820): DEC is added a second time instead of
  INC. The minor axis steps once and there is no third DEC. Usual set-ups never get there (it takes a start error or an INC that is too large).
- **Length**: LNTH bits 14:0 pixels with DST_LAST_PEL set, one fewer with it clear; 0 draws nothing. A point is a
  length of 1 with DST_LAST_PEL set.
- **LNTH bit 31** (LINE_DIS) set: no line, and the registers stay as written.
- **Afterwards** DST_X/DST_Y, DST_BRES_ERR and the interpolators hold their values at the last pixel of LNTH, whether
  DST_LAST_PEL let it be drawn or not. A second line without a new DST_Y_X starts on that pixel.
- X wraps at 13 bits, Y at 15: a line of 0x7FFF pixels comes round to the surface again.

**What a pixel gets.** Colours, Z, S and T add their X increment at every step in X and their Y increment at every step
in Y, both on a diagonal step, whichever axis is the major one. The interpolators wrap in their fields.

**The diffusion carry** ("Dithering") runs on along a line and into the next one. Pixels cut by the scissor or failed by Z
add to it; the last pixel, left out with DST_LAST_PEL clear, doesn't. With DITHER_INIT set it restarts at every pixel, so a line drawn
that way has no diffusion.

**Blending, fog, alpha and Z** work on lines as in trapezoids (run 20261222-095820).

**2D lines** take the scissor, DP_MIX (XOR checked) and DP_WRITE_MASK as fills do. A mono pattern lies on the screen as
in a fill (X mod 8, Y mod 8), not along the line; the Rage 128 reads it along the line. With **DST_POLYGON_EN** an X-major
line draws only the pixels that a step in Y follows, by the error, also for the last pixel; a Y-major line is drawn whole.

The Rage 128's lines ([2d-engine.md](../rage128/2d-engine.md), "Bresenham lines") walk like the 3D column, but there a zero
error also depends on the octant, DST_LAST_PEL draws one pixel more, and the position ends one step past the last pixel.

## Dithering [H]

pcipoke `device-tests/rage2_dither.py`, run 20261216-100748; `tools/rage2_dither_report.py RUN`. Flat and
ramped shaded trapezoids, both edges vertical, at ARGB1555 and RGB565; 40 cases, every pixel explained
by the rules below.

Both dither modes quantize the same value. With v the 8-bit integer part of the component (the
interpolator's fraction is dropped):

- 5-bit channels: M = 2v − (v >> 4) + (v >> 7); ARGB1555 green only: M − 1 where v bit 3 is set and
  bit 6 clear. RGB565 red and blue use the plain M.
- RGB565 green, 6 bits: M = 4v − (v >> 4) + (v >> 6).
- q = min(top level, (M + e) >> 4), e from 0 to 15 as below.

**Ordered** (SCALE_3D_CNTL DITHER_EN and SCALE_DITHER): e is the rank at (X mod 4, Y mod 8) of the
Rage Pro's table, in engine coordinates (rows {15, 7, 13, 5}, {3, 11, 1, 9}, {12, 4, 14, 6},
{0, 8, 2, 10}, {13, 5, 15, 7}, {1, 9, 3, 11}, {14, 6, 12, 4}, {2, 10, 0, 8}). Every v from 0 to 255 in
every cell, all three channels, at both formats: 100%. RGB565 is now measured, not assumed.

**Error diffusion** (DITHER_EN, SCALE_DITHER clear: the Mac OS driver's usual mode): e is an
accumulator of M's low 4 bits. Per channel and per pixel, in the order the engine walks them (each span
from its lead in the fill direction, spans in order): s = M + e, q = min(top, s >> 4), e = s & 15.

- **It runs on from span to span (corrected 2026-12-21).** A span starts with the carry the span before it
  ended with, and so does a trapezoid, and a triangle: one carry per channel runs through everything drawn.
- **DITHER_INIT (SCALE_3D_CNTL bit 3) restarts it**: with the bit set during the draw, every span starts at 0.
  Writing it set and clear again with nothing drawn does nothing. The Mac OS driver never sets it (none of
  the macrun streams' 168,534 trapezoids has it).
- **An engine reset (GEN_TEST_CNTL bit 8 off and on) clears it.** Idle waits, 2D fills and SCALE_3D_CNTL
  written 0 in between leave it alone.
- **Every pixel the engine walks adds to it, drawn or not**: pixels outside the scissor, off the surface's
  edges, on the wrapped part of a crossed row, that fail the Z test, killed by the alpha mask or the colour
  compare, or with DP_WRITE_MASK 0, each with the colour it would have drawn: the texel's when texturing,
  and when blending the blended one, destination included. So none of these changes the pattern, but an
  emulator that skips such pixels does.
- **It's one register per channel, in every dither mode** (runs 20261221-094135 and -094559, both cards alike).
  - Ordered mode leaves it at the rank of the last pixel walked, drawn or not, in every channel (eight draws ending
    at four entries of the table, one cut by the scissor, one right to left, one at RGB565, one with DITHER_INIT set).
  - With dither off each pixel adds M without the v >> 4 taken off: 2v + (v >> 7), or 4v + (v >> 6) for RGB565 green
    (six colour values at ARGB1555, three at RGB565). DITHER_INIT restarts it per span here too. The level is still plain v >> 3 or v >> 2: it
    ignores the carry. [?] Whether ARGB1555 green's extra −1 applies.
  - This matters only to a diffused draw that follows one in another mode, which the macrun streams never do.
- Measured on the card with drawings of known size (pcipoke `rage2_dither_carry.py`, run 20261221-094135, both
  cards, identical in all 76 cases; 14 more cases in run 20261221-094559): 34 cases reading the carry before and after one step, and 18
  drawings 37 pixels wide, flat and with fractional gradients, sloped, right to left, ARGB1555 and RGB565,
  every one of their 47,952 channel values as above.
- And on the macrun triangles already drawn (pcipoke `tools/macrun_diffusion.py`: edges, colours and Z
  from the streams' own register values, compared with the card's surfaces). 43 cases of up to 60
  overlapping triangles; 41 come out **exact, every pixel**, in at least one of eight runs on the two cards,
  the case with the 15-bit Y wrap and 4,424 crossed rows included. In run 20261210-135737 (II+DVD), 33 of 42:

  | The carry is                        | Cases exact | Pixels equal |
  |-------------------------------------|-------------|--------------|
  | never restarted, every pixel counts | 33 of 42    | 94.28%       |
  | scissored pixels don't count        | 29 of 42    | 83.63%       |
  | Z-failed pixels don't count         | 6 of 42     | 38.19%       |
  | neither counts                      | 6 of 42     | 37.07%       |
  | restarted per triangle              | 0 of 42     | 33.26%       |
  | restarted per trapezoid             | 0 of 42     | 30.86%       |
  | restarted per span                  | 0 of 42     | 29.31%       |

- **Slips.** Where a run isn't exact it follows the rule up to some row, the carry jumps there, and the rule
  goes on exactly with the new carry to the end of the case (or the next jump). The places differ from run to
  run on both cards; the three looked at are in slivers, spans of 1 to 3 pixels in two and up to 14 in the other.
  Narrow spans alone don't do it: 72 slivers of 400 rows a card, 1 to 16 pixels wide, flat and steep, with and
  without Z writes, had none (run 20261221-094135). [?] The cause. This is the
  run-to-run variation noted in [rage2c-pci-hardware.md](rage2c-pci-hardware.md). Not to be modelled.
- Why this section said "it restarts with every span" before: every flat span of `rage2_dither.py` is 32, 64
  or 128 pixels wide, and any multiple of 16 equal pixels brings the carry back to where it was, so its
  results fit both rules (and hid DITHER_INIT's effect).
- Right to left it runs from the lead on the right.
- Examples, v the same in every pixel: 0x44 (M 132: 8 + 4/16) draws level 9 every fourth pixel from the
  fourth on, 8 elsewhere; 0x47 (M 138: 8 + 10/16) draws 8, 9, 8, 9, 9, 8, 9, 9 repeating.
- This replaces the macrun analysis's "truncation plus noise" (rage2dvd-86box.md, "Error diffusion"):
  the mean is truncation of M/16, half a level below v/8 on average, and the ±1 moves are the carries.

**No dither** (DITHER_EN clear): q = v >> 3 (v >> 2 for RGB565 green). [?] ROUND_EN.

**Blending re-dithers.** The destination is expanded to 8 bits by bit replication (L → (L << 3) | (L >> 2),
6 bits (L << 2) | (L >> 4)), blended, and quantized like any other pixel. A blend that leaves the
colour unchanged (black added, or source alpha 0 with SRCALPHA / INVSRCALPHA) leaves level L where q of
its expansion says, L or L ± 1, in either dither mode; with dither off it stays. Every channel value of
the 12 cases matches (36,864); expanding with a plain shift instead matches 71%.
- A PCI RAGE IIC (4756h rev 0x7A) measures the same in every case of this section (see
  [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).

- **Dither at an ARGB8888 destination** (DITHER_EN set; the driver turns it off at 24 and 32 bpp) writes
  the channels scaled down, the same on a PCI RAGE IIC: 0x80 → 0x70, 0x5A → 0x43, 0xFF → 0xE0, 0xA4 → 0x7B
  (pcipoke `rage2_cl8_fixed.py`, run 20261218-095827). [?] The rule.

## Alpha writes [H]

pcipoke `device-tests/rage2_alpha.py`, run 20261216-101734; `tools/rage2_alpha_report.py RUN [--rows
CASE]`. A 64 × 8 destination filled (2D) with a background whose alpha is clear or set (ARGB1555 0x1CE7 /
0x9CE7, ARGB8888 0x00383838 / 0xAA383838), then eight one-row shaded trapezoids, colour (0x80, 0x40,
0x20), no dither, with ALPHA_START 0, 127, 128, 255, 127.5, 255.5 and two ramps of 4 a pixel (0..252,
2..254). Every SCALE_3D_CNTL set-up: no blending, diffusion dither, blends ONE/ZERO, ZERO/ONE,
SRCALPHA/INVSRCALPHA, factor codes 6/7, fog; and textured with a uniform ARGB1555 texture whose alpha bit is
clear or set, under TEX_MAP_AEN with and without TEX_AMASK_AEN / TEX_AMASK_MODE, neither, and TEX_MAP_AEN
with SRCALPHA blending.

- **Every pixel 3D writes has alpha 0**: the ARGB1555 bit clear, the ARGB8888 byte 0x00, whatever the
  iterator (0 to 255, ramps included), the background's alpha, the blend, dithering, fog or the texel's
  alpha. Nothing is kept from the destination: blending ZERO/ONE over an alpha-set background rewrites
  every pixel with the background's colour and alpha 0 (0x9CE7 → 0x1CE7, 0xAA383838 → 0x00383838).
  DP_WRITE_MASK was all ones. 2D fills keep bit 15 and the alpha byte (the backgrounds read back as
  filled).
- **Alpha still works as a factor.** SRCALPHA blending follows the iterator (row 0 leaves the colour,
  rows 255 and 255.5 give the source colour), and with TEX_MAP_AEN the texel's alpha bit (alpha 0 or
  255) replaces it. TEX_AMASK_AEN drops a pixel whose texel alpha bit is 0 (the background stays, alpha
  included); with TEX_AMASK_MODE as well it draws. Without TEX_MAP_AEN the texel's alpha does nothing.
- **Factor codes 6 and 7** (the Rage Pro's DSTALPHA / INVDSTALPHA) don't read destination alpha: the
  same pixels over alpha clear and set. They're bitwise, see "Blending and fog". On a PCI RAGE IIC
  source 6/7 are 4/5 (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).
- **Fog (ALPHA_FOG_EN 2) drew 0** (black, alpha 0) on every row because these cases had both blend
  factors ZERO: fog is a blend with the fog colour, see "Blending and fog".
- **Alpha 127 and 128 blend the same**: the card's product, see "Blending and fog".
- **There is no ARGB4444 destination**: DP_PIX_WIDTH destination 15 stalls the 3D engine (all 14 cases;
  an engine reset clears it).
- A PCI RAGE IIC (4756h rev 0x7A) writes the same alpha in every case of this section; the factor
  code 6/7 cases' colours differ (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).

## Blending and fog [H]

pcipoke `device-tests/rage2_blend.py`, run 20261216-103847; `tools/rage2_blend_report.py RUN`. ARGB8888
destination (no dithering), background d = X in every channel (a 3D ramp), one blended trapezoid over it
with a constant source colour and alpha stepping down the rows: every (d, alpha) for three source values
with single terms, the usual pairs, ONE/ONE and fog (16 cases), and every source x destination factor code
pair at 16 alphas (64 cases). All 3,932,160 channel values fit:

- **out = min(255, T(s, Fsrc) + T(d, Fdst))**: two products, each rounded on its own, added, saturated.
  The measured single terms added give the SRCALPHA/INVSRCALPHA case exactly.
- **T(x, f)**, a colour x scaled by a factor f (closed form found 2026-12-21, all 65,536 entries of the measured table
  [rage2dvd-blend-product.txt](rage2dvd-blend-product.txt)). With F = f + 1 split into nibbles, H = F >> 4 (0 to 16) and L = F & 15:

      T(x, f) = ((x H >> 3) + (x L >> 7)) >> 1

  that is x F / 256 with each part cut to half units before they are added. So it's x (f + 1) >> 8 or one below it, not
  symmetric, T(x, 255) = x, T(x, 0) = 0, and alpha 127 and 128 scale a colour the same way for 192 of the 256 colours.
- **Factors** (ALPHA_BLEND_SRC 18:16, ALPHA_BLEND_DST 21:19), "other" being the other side's colour
  channel and a the alpha iterator's integer (or the texel's alpha, see "Alpha writes"):
  0 zero, 1 one (255), 2 other, 3 255 − other, 4 a, 5 255 − a, **6 a OR other, 7 255 − (a AND other)**
  (bitwise; no destination alpha is read). **A PCI RAGE IIC differs on the source side**: there
  ALPHA_BLEND_SRC 6 and 7 are 4 and 5 (a, 255 − a); destination 6/7 and everything else in this section
  are the same (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).
- **Codes 6/7 are bitwise in every mode tried** (pcipoke `device-tests/rage2_blend67.py`, run
  20261218-094255, 52 cases; `tools/rage2_blend67_report.py RUN --table 20261216-103847`): the rule above
  explains every ARGB8888 channel value with a the texel's alpha under TEX_MAP_AEN (as for 4/5), in fog
  with the fog colour as d (every pair of codes 4–7), and with SCALE_3D_CNTL bit 9 cleared or bit 10 set
  (no change). The same holds at ARGB1555 and RGB565 (below).
- **Fog (ALPHA_FOG_EN 2) is the same blend with the fog colour, DP_FRGD_CLR, in place of the destination**:
  min(255, T(s, Fsrc) + T(fog, Ffog)), the factors taken from the same fields, "other" for the source
  being the fog colour. The destination isn't read. The Mac driver fogs with SRCALPHA/INVSRCALPHA
  (SCALE_3D_CNTL 0x012C12C5 and the like) and DP_FRGD_CLR the fog colour (0xFFFFFFFF, 0xFF4C99E6, ...).

**Into 16 bpp** the parts measured above simply follow each other: the destination's levels are expanded by bit replication
("Dithering"), blended with T, and the result is dithered with the running carry like any other pixel. Checked without a
new run (2026-12-21):

| Data (both cards)                                    | Blend, dither                      | Result                            |
|------------------------------------------------------|------------------------------------|-----------------------------------|
| macrun geom, transparent Gouraud triangles, ARGB1555 | ONE / INVSRCALPHA, error diffusion | 31 of 34 cases, every pixel       |
| `rage2_blend67_16bpp`, ARGB1555 and RGB565           | source 4 to 7 over ZERO, no dither | 196,608 of 196,608 channel values |

- The macrun cases are real overlapping triangles, 4.2 million blended pixels a run, the same 31 cases exact in all seven runs
  (pcipoke `tools/macrun_diffusion.py RUN --blend BLEND_RUN --group geom`). Expanding with a shift instead gives 32% of the pixels.
- The other three cases are the "offscreen" ones, whose triangles reach far past the screen and blend with VRAM that wasn't
  recorded (next point).

Measured directly since: pcipoke `device-tests/rage2_blend16.py`, run 20261221-111621, 99 cases over a surface of noise on both cards,
**every pixel exact** (`tools/rage2_blend16_report.py RUN`): ARGB1555 and RGB565, error diffusion, DITHER_INIT, ordered and no dither;
all pairs of factor codes 0 to 5, and 6 and 7 with each card's own rule; fog; ARGB1555 and ARGB4444 textures.

- **A pixel that isn't drawn blends with what lies at its address**, base + y × pitch + x, as memory is at that moment: left of X 0 the
  end of the row above, past the right edge the row below, above and below the surface whatever is there. Only the dither carry shows it.
- **Each draw sees what the one before it wrote**, down to single pixels drawn six times in a row.
- The colour iterators' increments count without their low 4 bits, as the registers keep them (24:4).

## Z per pixel [H]

pcipoke `device-tests/rage2_z.py`, run 20261216-142008; `tools/rage2_z_report.py RUN [--rows CASE]`. One
trapezoid a case with the Z buffer written at every pixel (Z_CNTL 0x171: test ALWAYS), shaded
(SCALE_3D_CNTL 0x2902C5), textured (0x51290285, a uniform texture with its alpha bit set) and textured with
S and T moving; nine lead patterns (vertical, one or two steps right, half a pixel a row, steps left, steps
before the first row, slopes over 6 and 8 rows) and three Z sets (whole, fractional and negative
increments); 81 cases.

- **Every Z value is the plane, truncated**: Z_START + row × Z_Y_INC + (x − DST_Y_X's X) × s × Z_X_INC,
  s = +1 with DST_CNTL bit 0 set and −1 without, the integer part of the S.16.12 field. 8,226 of 8,226
  pixels; rounding instead gives 4,236. A lead step counts as one Z_X_INC (in its direction), steps
  before the first row included.
- **Texturing changes nothing**: shaded, textured and S/T-moving cases write the same pixels and the same
  values. (Unlike S/T, which walk properly only while texturing; see "3D registers".)
- A PCI RAGE IIC (4756h rev 0x7A) measures the same in every case of this section (see
  [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).

## Texturing: addressing, mip level, palette [H]

pcipoke `device-tests/rage2_tex.py`, runs 20261216-143152, -143627, -144036 and -144810;
`tools/rage2_tex_report.py RUN [--rows CASE]`. Textures whose texels encode their own coordinates (or a
palette index), CPU-written to VRAM, point sampled onto an ARGB8888 surface without dithering, so each
pixel names the texel it read. Filtering is in the next section.

**Addressing** (mip maps off; 32 × 32, 32 × 8 and 8 × 32 ARGB1555 maps; 24,576 of 24,576 pixels):

- The whole map is 2^26 in S and T whatever its size. With s = log2 of the larger side,
  u = (S >> (26 − s)) & (width − 1), v = (T >> (26 − s)) & (height − 1): the texel holding the
  coordinate, wrapping at the edges, for negative S too. A map of 2^k is read from TEX_k_OFF.
- **S/T stepping** (runs 20261216-152459 and -154900, `rage2_tex_st`, 17 cases, every pixel of each
  fitted by one walk). Write m(v) for v without its low 5 bits (v & ~31, two's complement, so a negative
  value rounds down, not toward zero):
  - Each step along a span adds m(XI), then XI += X_INC2. XI starts each row at that row's XINC.
  - Each row adds m(YI) to the row's S, then YI += Y_INC2 and XINC += XY_INC2.
  - S starts at START (bits 25:5), XINC at XINC_START, YI at Y_INC. T likewise.
  - So only the **first-order increments lose their low 5 bits, at every step**. The second-order terms
    X_INC2, Y_INC2 and XY_INC2 keep theirs and carry them into XI, YI and XINC, whose low bits are
    dropped only where they are added. The registers keep all bits (27:0 and 26:0).
  - Right to left (DST_X_DIR clear), the span counts from the lead pixel in the same way.
  - **Where a row's step falls among the lead edge's** (fitted on the macrun streams, 2026-12-21): when the span
    runs the way the lead steps (TRAP_FILL_DIR = DST_X_DIR, the lead moving into the span), S and T take every lead
    step of the row first and the row's step last; when it runs the other way, the row's step first, then the lead
    steps. In exact arithmetic the order doesn't matter; with the low bits dropped at every addition it moves a
    texel boundary by a unit now and then. Steps before the first row come before any row step, and the steps after
    the last row belong to the trapezoid that drew it (the next trapezoid carries on from there).
  - **A span that runs against the direction of the increments** (TRAP_FILL_DIR ≠ DST_X_DIR: the lead moving away
    from the span) steps by X_INC2 + NOT XINC, that is X_INC2 − XINC − 1, then adds X_INC2 to it at every pixel
    as usual: the negation is a NOT without the +1. It shows only where a point lands exactly on a texel boundary, which
    decided 19 cases of the tex group.
  - A second trapezoid drawn straight after, with no new S/T writes, carries on from where the first
    left S, XINC and YI.
  - In size: dropping the low bits moves an edge by one pixel at most over a 64-pixel span (an
    increment of T32/7 + 5 crosses each texel boundary one pixel later than its full value says).

**Mip level** (a 64 × 64 chain of 7 levels, point sampling, 38 cases):

- The level is the largest L with step ≥ 9/8 × 2^(L − 1) level-0 texels, at most the chain's last:
  level 1 from 1.125 texels a pixel, 2 from 2.25, 3 from 4.5, 4 from 9. Ramps along S, along T and down
  the rows cross at exactly those values.
- **The step down the rows follows the span too** (fitted on the macrun streams, 2026-12-21): at the k-th pixel of a
  span it is Y_INC + k × (XY_INC2 AND NOT 127), the second-order term without its low 7 bits, subtracted instead
  for a span that runs against the increments (TRAP_FILL_DIR ≠ DST_X_DIR), which also starts one term in (k + 1).
  The steps along X are XINC as walked, low bits included. Without this ten of the tex group's mipmapped cases miss;
  with it all are exact.
- The step is the largest of the four: S and T along X (the step out of the pixel, XINC_START + k ×
  X_INC2, so the level changes along a quadratic span) and S and T down the rows (the row's Y_INC). Not
  a vector length and not a sum.
- At the chosen level the texel is the addressing rule's, every pixel.

**CL8 palette** (16 × 16 texture of indices 0..255, palette entry i = (i, 255 − i, i XOR 0x5A)):

- **The texture palette is the DAC's palette, the screen's.** Loaded through the DAC ports (index at
  block 0 + 0xC0, data at 0xC1) or through TEX_PALETTE (0x37C, index << 24 | RGB, with DAC_CNTL bits 8,
  10 and 11 set as the Mac driver writes it), the same 256 entries come back from the DAC's read port and
  colour the texture. So a CL8 draw's palette is what the screen shows (ATI's SDK warns that palette
  loads disturb the display).
- **The index counts only while DAC_CNTL bit 11 is set during the draw.** Without it every texel draws
  entry **DAC_MASK AND V**, whatever the texture holds (pcipoke `rage2_cl8_fixed.py`, run
  20261218-100326). DAC_MASK is the DAC's pixel mask (block 0 + 0xC2, the VGA PEL mask), which this
  BIOS's POST never writes, so it keeps a power-up value (0x90 in that boot). **V isn't a constant of the
  chip: it changes between boots.** In that boot it was 0xD7 for most of each span and 0x0C for its last
  5–7 pixels, where that boundary moves from row to row: masks 0xFF, 0x5A, 0xA5 and 0 drew 0xD7 / 0x0C,
  0x52 / 0x08, 0x85 / 0x04 and 0. In run 20261221-091729 (power-up mask 0x80) it was **0x53 for the whole
  span**: the same masks drew 0x53, 0x52, 0x01 and 0. The "fixed entries" seen before, 209 on 16 December
  and 128 in an earlier boot on 18 December, are other boots' DAC_MASK AND V (neither mask was read). Not to
  be modelled as a value. Z, dither, blending, the map size, an ARGB1555 destination and CLR_CMP_MASK change
  nothing (run 20261218-095827). With bit 10 alone V reads as 1 (mask 0x5A drew 0). [?] Where V comes
  from. On a PCI RAGE IIC V is 0 (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).
- With bit 11 set the mask is ignored (mask 0x0F still drew all 229 entries the texture holds), and bits
  8 and 10 make no difference.
- Entries are 8 bits and the texture reads all 8, with the DAC in 6- or 8-bit mode (DAC_CNTL bit 8); a
  6-bit read shows the top 6 bits, and a byte written through the DAC ports in 6-bit mode is stored as
  its low 6 bits shifted up (seen on one entry, the fixed one, run 20261216-144036).
- TEX_PALETTE reads back 0. **Its writes reach the palette only with DAC_CNTL bits 10 and 11 both set**; bit 8 doesn't matter (run
  20261222-095820, all 256 entries read back through the ports). With neither, or bit 11 alone, nothing changes; with bit 10 alone only
  entry 0 does, to one of the last colours written. The DAC's read port gives the same odd colour for every entry while both are set.
  CONFIG_STAT0 bit 5, which the Mac driver sets around
  its first load, makes no difference.
- The Mac driver's sequence for the chips it supports (RAGE II 0x201–0x205, IIC, LT; see
  [rage-mac-suite-results.md](rage-mac-suite-results.md), "Palettes") keeps bits 8, 10 and 11 set while
  it draws; the Windows driver loads through the DAC ports with bit 8 set and bit 11 clear.

## Lighting a texture (TEX_LIGHT_FCN) [H]

pcipoke `device-tests/rage2_light.py`, run 20261221-111621, 29 cases on each card, `tools/rage2_light_report.py RUN`: 256 × 256 maps drawn 1:1
on ARGB8888, texel and shaded colour over all 256 values each, and noise in everything. Every pixel exact, both cards the same.

SCALE_3D_CNTL 23:22, with c the texel's colour, i the shaded (iterated) one, ta and ia their alphas, T the blender's product
("Blending and fog"), and a = ta if TEX_MAP_AEN is set (and TEX_AMASK_AEN clear, see below), else ia:

| Function   | Colour, TEX_MAP_AEN set                 | Colour, TEX_MAP_AEN clear | Alpha for the blender |
|------------|-----------------------------------------|---------------------------|-----------------------|
| 0 replace  | c                                       | c                         | a                     |
| 1 modulate | T(c, i)                                 | T(c, i)                   | a                     |
| 2 decal    | min(255, T(c, ta) + T(i, 255 − ta))     | T(c, ia)                  | ia                    |
| 3          | T(c, ta)                                | T(c, ia)                  | a                     |

- The texel is the first operand of T: T(c, i) and T(i, c) differ.
- Under modulate the two alphas are not multiplied: one or the other reaches the blender.
- Decal without TEX_MAP_AEN isn't a decal: the shaded colour drops out.
- Blending, fog and dither come after, on the lit colour.
- Texels expand by bit replication, ARGB1555, RGB565 and ARGB4444; the 1555 alpha bit is 0 or 255.
- **With TEX_AMASK_AEN set the texel's alpha is only the mask** (the macrun streams, 2026-12-21): the blender, the fog
  and functions 0, 1 and 3 get ia, as without TEX_MAP_AEN. Under TEX_BLEND_FCN 3 they get its weight instead, mask or not
  (see "Texturing: filtering and blending between levels"). Decal still weighs by ta (the streams' decal cases, op4, come
  out exact with ta and not with ia). The Mac driver sets the mask with every alpha-mapped texture, so in practice its
  blends and fog use the shaded alpha, or under TEX_BLEND_FCN 3 the weight. Without that rule most of the streams' textured
  cases with blending or fog miss (combos, glblend, the fog groups); with it every one is exact. (rage2_light.py drew
  without the mask, so its findings stand.) A pixel the mask kills still adds to the dither carry with the colour it would
  have drawn, blended or fogged with ia.

## Texturing: filtering and blending between levels [H]

pcipoke `device-tests/rage2_tex.py` (`rage2_tex_filter`, `rage2_tex_mipblend`), runs 20261216-150641 and
-151005. A 32 × 32 ARGB1555 texture whose red is 0 or full by u's parity and green by v's (so red reads
the U weight and green the V weight; blue, full where both are odd, their product), magnified 256 times so
every 1/256 of a texel shows; a 7-level chain of flat-coloured levels with the step rising along a row.

- **Bilinear**: the coordinate is taken half a texel back, the texel pair is (S >> shift) and the next,
  and only **3 bits** of the fraction count (eighths of a texel, truncated). With f in eighths each step is
  **((p (8 − f) >> 2) + (q f >> 2) + 1) >> 1**, both products cut to half units before the sum is rounded, **along V first, then along U**.
  (Corrected 2026-12-21. The rounded (a(256 − f) + b f + 128) >> 8, U before V, that stood here agrees on this texture's 0s and
  255s but only on 37% of the pixels of a map of noise.) All pixels: `rage2_light_filter`, noise at 8 bits a channel, and the runs
  above, magnified 256 and 1024 times and minified (2 + 1/256 texels a pixel); wraps like point sampling.
- **Alpha isn't filtered**: the blender, the decal function and the alpha mask get the alpha of the texel *holding* the coordinate, the
  point-sampling texel without the half-texel offset (ARGB8888 and ARGB4444). TEX_LIGHT_FCN works on the filtered colour.
- **When it filters**: BILINEAR_TEX_EN (SCALE_3D_CNTL bit 25) filters only while magnifying, TEX_BLEND_FCN
  2 (bits 27:26) only while minifying. **With TEX_BLEND_FCN 2 or 3 and BILINEAR_TEX_EN clear, a magnified pixel isn't
  written at all** (corrected 2026-12-21, `rage2_trilinear.py`: every pixel below a step of 1.0 keeps the background, both
  cards; 86Box's comment said as much). It is still filtered: it moves the dither carry with the bilinear colour, as if
  BILINEAR_TEX_EN were set (`unwritten_carry`, run 20261221-152149: every pixel of 11 bands drawn after 12 unwritten
  rows). This said "point sampled" before: the case it came from drew on a black background,
  where nothing drawn and black texels look alike.
  Magnification ends at a step of exactly 1.0 level-0 texels a pixel (0.998 is filtered, 1.0 isn't), so
  between 1.0 and the level-1 threshold (1.125, see the previous section) the largest map is minified.
- **The alpha mask while filtering** (TEX_MAP_AEN, TEX_AMASK_AEN): a pixel is dropped exactly when the
  texel *holding* its coordinate (the point-sampling texel, no half-texel offset) has its alpha bit
  clear; the pixels drawn are filtered as usual, the masked texel's colour included. NEAREST_TEX_VIS
  (bit 9) makes no difference here.
- **The mask reads one bit: the lowest of the alpha** (2026-12-21, `rage2_trilinear.py`): an ARGB8888 texel is dropped when
  bit 24 is clear, whatever the rest of its alpha (an alpha of 254 kills, 1 doesn't; every pixel of three cases with noise
  alphas). With ARGB1555 that is the alpha bit; with ARGB4444 bit 12 (`mask_4444`, run 20261221-152149, every pixel). The texel is the
  point-sampling one at the level drawn: level L for FCN 1 at weight 0 and for FCN 3, level L + 1 for FCN 1 above 0.
- **TEX_BLEND_FCN 0 and 2** take the level by the 9/8 rule (previous section).
- **TEX_BLEND_FCN 1** blends the nearest texels of level L = floor(log2 step) and L + 1. With k the eighth
  of the octave the step is in (k = floor(8 (step − 2^L) / 2^L)), level L + 1 weighs W = 32k − 16 out of
  256 for k ≥ 1 and 0 for k = 0 (constant within each eighth); with w = W / 16 the colour is
  **((c (16 − w) >> 3) + (c' w >> 3) + 1) >> 1**, c from level L and c' from level L + 1 (corrected 2026-12-21: a plain rounded lerp gives only 152
  of the 256 pixels of a row, this all of them) (255 → 239, 207, 175, 143, 112, 80, 48, then level L + 1 at the next power
  of two). **Both levels are point sampled**, BILINEAR_TEX_EN set or not (noise, 2026-12-21). **Alpha and mask follow the
  weight**: the texel of level L while it is 0, of level L + 1 from the second eighth on, unblended (every pixel of
  `rage2_trilinear.py` fcn1_alpha and fcn1_mask; the flat levels before had the same alpha on every level and couldn't tell).
- **TEX_BLEND_FCN 3** draws level L = floor(log2 step) (no 9/8 bias) with the texel's alpha replaced by
  (256 − W) & 0xFF, W as for FCN 1: 0 in the first eighth of the octave, then 240, 208, 176, 144, 112,
  80, 48 (read through SRCALPHA blending over black and the product table of "Blending and fog"; the
  same with or without TEX_MAP_AEN). With 3D writing alpha 0 it only shows through blending.
  **Level L is filtered bilinearly** (noise, 2026-12-21; without BILINEAR_TEX_EN too, minified). **While magnified the weight
  is 0, so the alpha is 0** (and without BILINEAR_TEX_EN nothing is drawn, above).
  **The weight is the alpha almost everywhere it is used** (`rage2_trilinear.py` alpha cases, every pixel): what the blender
  and fog get, with TEX_MAP_AEN or without and with the alpha mask on too (where otherwise the shaded alpha goes, see
  "Lighting a texture"); light function 3's factor; and in a decal without TEX_MAP_AEN, T(c, weight) in place of T(c, ia).
  Only a decal under TEX_MAP_AEN still weighs texel against shade by the texel's real alpha, and its blender still gets the
  weight. The mask still reads the texel.
- **The Mac driver's trilinear** (SCALE_3D_CNTL 0x5E290285: FCN 3, BILINEAR_TEX_EN, mask on, no blending) is therefore
  level L = floor(log2 step), bilinear, and nothing else: the weight goes nowhere. With blending on (0x5E290A85) the weight
  is the source alpha, so a second pass would blend level L + 1 over it, the "two-pass trilinear" ATI's names suggest. The
  RAVE driver draws one pass. Both exact on both cards, ARGB1555 with error diffusion.
- **Maps that aren't square** (runs 20261221-150805, -152149 and -155358, the last two with known noise after the maps;
  64 × 16, 16 × 64, 16 × 128, 8 × 64, 4- and 2-byte texels): exact while both sides have texels, and **exact past the
  short side's last level too, every pixel, both cards**. There the exponent (log2 side − level) is negative, 15 or 14 in
  4 bits, and goes through a decoder that is right only for 0 to 10:
  - for 0 to 10 the row pitch is 2^e and the coordinate is masked to e bits;
  - otherwise the pitch is several shifts ORed: as if lines 0–7 decoded the low 3 bits (but not for 8 to 10), line 8
    fired on bit 3 alone, line 9 on bits 3 and 0, line 10 on bits 3 and 1, and the row number v were ORed in at every line
    that fires. **15 (one level past) gives shifts 7, 9 and 10**: rows 1, 2, 3 at 1664, 3328, 3968 texels (0x680, 0xD00,
    0xF80, the last an OR, not a sum). **14 (two levels past) gives 6 and 10**: row 1 at 1088. The height field and the
    texel size don't enter;
  - the coordinate is masked to the lowest shift's bits: 7 bits one level past, 6 two levels past. So a 2 × 1 level read
    at row 1 reads the two texels after it; a 1 × 1 level's neighbour half a texel back (−1) reads 63 texels on.

  Bilinear neighbours come from the coordinate before masking, so −1 wraps to the far end; S and T count only in their
  low 26 bits. Drivers get here only by minifying a non-square map past its short side.
- **CL8** minified and filtered, all four functions: exact, as any 8-bit map (palette loaded through the DAC, DAC_CNTL bit 11
  set while drawing).
- Measured with pcipoke `device-tests/rage2_trilinear.py`, runs 20261221-150805, -152149 and -155358 (54 cases on each
  card); `tools/rage2_trilinear_report.py RUN` draws each case again with `tools/rage2_render.c`. On the PCI RAGE IIC every
  case is exact (but for the first run's reads past its maps, into memory it hadn't set). On the II+DVD the same, but
  for a few pixels: **a misread in this card's minified bilinear texture fetches**, not a rule (see "A flaky texture fetch
  on this card" below).
- A PCI RAGE IIC (4756h rev 0x7A) measures the same in this section and the one above, apart from the
  fixed CL8 entry (see [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).

## A flaky texture fetch on this card [H]

pcipoke `device-tests/rage2_vram_weak.py`, run 20261221-154429, both cards; `tools/rage2_vram_weak_report.py RUN`.

- **What was seen**: in `rage2_trilinear.py` (runs 20261221-150805 and -152149) every II+DVD-only stray pixel, green 1 to 3
  higher than the rule, is the texel 0xC66516E3 at VRAM 0x305150 read with its bit 11 set, in a bilinear fetch.
- **It's not the memory cell.** The same word, holding that value, 0, or all ones but bit 11, read 12,200 times a value by
  the CPU (singles, 64-byte blocks, after 2 s), copied 200 times by the 2D engine, point sampled and bilinear magnified
  (20,480 fetches): never wrong. All 4 MB filled with four patterns and read twice: no wrong dword anywhere.
- **It's minified bilinear fetches of that data, wherever it lies.** A 16 × 16 map with 0xC66516E3 as a texel, drawn 20
  times bilinear minified (TEX_BLEND_FCN 2, about 2 texels a pixel): 17 odd pixels with the word at 0x305150 and 32 with it
  at 0x345150, 49 of 7,680 fetches (0.6%), each exactly that texel with bit 11 set. Point sampled minified: none. Other
  texels with bit 11 clear, thousands of them in the trilinear runs: none. So it depends on the data and on the minified
  bilinear access pattern, not on the address. [?] What about 0xC66516E3 (bit 11 a lone 0 between 1s at bits 12 and 10 is
  common in noise, so it isn't that alone; the words fetched just before may matter).
- **The PCI RAGE IIC never does it** (the same cases, every pixel steady). One card can't tell a fault of this board, such
  as marginal memory timing, from the chip's margin. Not to be emulated.
- **What it means for the results**: only bilinear minified fetches on the II+DVD are at risk, as a rare single pixel with
  one channel's low bits off. Every rule on this page was fitted to exact equality and checked on the IIC, which shows
  none of it, and the macrun replays of this card are exact; so no finding rests on it. A II+DVD-only stray pixel in a
  minified bilinear draw is to be suspected first. pcipoke's boot VRAM test doesn't catch it, and couldn't: it's not the
  memory.

## The front-end scaler [H]

pcipoke `device-tests/rage2_scaler.py`, runs 20261222-091435 and 20261222-092943 (90 cases on each card); `tools/rage2_scaler_report.py
RUN`. **Both cards draw every case the same**, and the rules below give every pixel of 88 of them (the other two are listed at the end).

**Starting it.** With SCALE_3D_FCN 1 and DP_SRC's foreground source 5, a write of DST_HEIGHT_WIDTH, DST_X_WIDTH or DST_WIDTH draws a
stretched copy (DST_HEIGHT alone starts nothing). With foreground source 1 the same write is a plain fill with DP_FRGD_CLR. With 3, a
copy, the engine stalls until it's reset.

| Register                                                       | What                                                                                              |
|----------------------------------------------------------------|---------------------------------------------------------------------------------------------------|
| SCALE_OFF 0x1C0 (TEX_0_OFF)                                    | the source, a byte address                                                                        |
| SCALE_PITCH 0x1EC (S_Y_INC)                                    | pixels a row                                                                                      |
| SCALE_WIDTH 0x1DC, HEIGHT 0x1E0 (TEX_7_OFF, TEX_8_OFF)         | the source's size; a height of 0 acts as 1                                                        |
| SCALE_X_INC 0x1F0 (RED_X_INC), SCALE_Y_INC 0x1F4 (GREEN_X_INC) | source pixels a pixel and a row, 16 fraction bits                                                 |
| RED_START 0x3C8, SCALE_VACC 0x1F8                              | where the first pixel and row are in the source, 16 fraction bits                                 |
| BLUE_START 0x3E0, BLUE_X_INC 0x3D8                             | YUV: the pace of the chroma, in pairs of pixels, see below                                        |
| DP_PIX_WIDTH 31:28                                             | the source's format: 2 CL8, 3 ARGB1555, 4 RGB565, 6 ARGB8888, 7 RGB332, 11 YUV 4:2:2, 15 ARGB4444 |

**Which source pixel.**

- An accumulator is **a source pixel and a signed 21-bit remainder**, 16 bits of it the fraction. The source pixel starts at 0, the remainder
  as the start. Whenever the remainder isn't negative, its whole pixels go to the source pixel; every step adds the increment, wrapping at
  21 bits. The low 4 bits of starts and increments are dropped.
- So a start is −16 to just under 16 source pixels (16 is −16, 33 is 1), and below 0 the first pixel repeats until the remainder has
  caught up. The source pixel itself runs on: sources up to 1024 pixels wide were drawn.
- Increments work up to just under 16. From there on bit 20 makes the remainder negative and the walk stops now and then: 20.25 goes 0, 0,
  8, 8, 17, 17. 36.25 is 4.25 and 130 is 2. A negative one doesn't walk backwards: −0.5 stays for 33 pixels and then jumps by 15.
- Past the source its last pixel repeats.
- The first pixel drawn gets the start whatever DST_X_DIR and DST_Y_DIR say: a rectangle drawn backwards is a **mirror image**.
- No sign of a line buffer running out: 1024 pixels filter like 48.

**The filter.** Unless SCALE_PIX_REP (SCALE_3D_CNTL bit 8) is set, a pixel is weighted from the four around its position by the top **4
fraction bits**, down first and then across. Each step is rounded like the blend between two mip levels ("Texturing: filtering and
blending between levels"): with p and q weighted 16 − f and f, ((p (16 − f) >> 3) + (q f >> 3) + 1) >> 1. There's no half-pixel offset: a
position of exactly n is source pixel n.

**What a scaled pixel goes through** is mostly what a 3D pixel does:

- 5- and 6-bit channels are widened by repeating their top bits while SCALE_3D_CNTL bit 0 is set, with zeros while it's clear.
- Blending and fog as in 3D. Without TEX_MAP_AEN, or with the alpha mask on, the alpha is ALPHA_START's. **With it, it's the wrong pixel's**: the source pixel to the
  right of the one drawn, never filtered; and when filtering, also one down, unless the weight down is 0.
- The alpha mask kills pixels as in 3D. When filtering it looks at the source pixel closest to the position. Colour compare: see the next section.
- The Z test and Z writes apply, from Z_START.
- ALPHA and Z add their X increment at every pixel along a row and their Y increment at every row, whichever way the rectangle is drawn (runs
  20261222-095820 and 20261222-105853).
- **DP_MIX applies** (XOR and "leave" tried), and so does DP_WRITE_MASK.
- The dither is 3D's in all its modes, with the diffusion carry running on from row to row. The alpha bit or byte is written 0.

**CL8 sources** (run 20261222-095820) draw the DAC's palette and are filtered as its colours. As with textures it takes DAC_CNTL bit 11; without it
every pixel is one arbitrary entry that changes from boot to boot on the II+DVD (0, then 0x80) and is 0 on the IIC.

**YUV 4:2:2 sources** (the same run, every luma against 81 pairs of chroma, and noise; run 20261222-105853 for the chroma's walk, the compare, the
mask and the alpha; run 20261222-110840 for shrunk sources and the last three while filtering): **format 11 is U, Y0, V, Y1** in memory, and these rules give every
pixel, one to one and enlarged:

- Luma and chroma are filtered separately, each by the filter above, as they are in the source. Down, the chroma goes with the luma.
- **Across, the chroma is a shift register of two pairs**, first pairs 0 and 1. Whenever BLUE_START + x BLUE_X_INC reaches a new pair, the second one
  moves up and the pair after the luma's own is loaded behind it. The filter works between the two, by BLUE's fraction. So BLUE gives the
  fraction and the pace but not the place: at half the luma's start and increment, as a driver sets it, that's the right pair; an increment of 0
  keeps pair 0, and one of 1.0 with a luma increment of 1.0 stays with the luma. Whole pairs in BLUE_START are shifts at the first pixels,
  one each, and a new pair reached in one of them is lost. Two pairs in one step put the luma's own pair in front; three or four, the one before it
  (luma increments of 3 and 7 tried). So a source shrunk by more than about 4 has its chroma one pair to the left. [?] The second pair then.
- Then the result is converted, every product rounded down. With y = Y clamped to 16..235, less 16, and u, v = U, V clamped to
  16..240, less 128:

      L = 9 y >> 3
      R = L + (25 v >> 3)
      G = L - (25 u >> 6) - (13 v >> 4)
      B = L + 2 u                              each clamped to 0..255

- SCALE_3D_CNTL bit 10 makes U and V signed (their top bit is inverted first). Bit 0 makes no difference.
- **Colour compare takes the source unconverted**: U, Y and V in the places of red, green and blue. While filtering, the two source pixels on the right have the
  chroma's second pair, not necessarily their own, and with SCALE_3D_CNTL bit 9 clear only the upper two count while the weight down is 0.
- **The alpha is bit 0 of the pair's second luma byte**, 0 or 255 for both its pixels, and the alpha mask looks at the same bit. With TEX_MAP_AEN and no
  mask it's the next source pixel's, as always. While filtering, an odd source pixel in the row below has bit 4 of that byte instead of bit 0. So neither is of any
  use with a picture.
- **The closest source pixel**, for the mask and for the compare with bit 9 set, is the right one only if the luma's and the chroma's fraction are both
  at half or more (doubled pictures tried); down, as with other sources.
- **Format 12** has the same byte order but repeats the source's first row for the whole rectangle, on both cards, whatever SCALE_VACC and SCALE_Y_INC
  say. [?] What it's for.

**Afterwards** DST_X, DST_Y, DST_WIDTH, DST_HEIGHT and RED_START are as written. SCALE_VACC has moved, but not to the next row: it holds
the last row's fraction, plus 1.0 if the last step reached a new source row. A second draw without a new SCALE_VACC starts from there. (Its upper
bits differ after a start or an increment past 16. [?])

**Time a pixel** (`rage2_time.py`, run 20261222-093100, 512 pixels a row, engine clocks as in "Time a pixel, by mode"):

| Mode                           | II+DVD, clocks | IIC PCI, clocks | II+DVD, ns | IIC PCI, ns |
|--------------------------------|----------------|-----------------|------------|-------------|
| own size, filtered, 16 bpp     | 1.85           | 1.54            | 28         | 21          |
| doubled, filtered, 16 bpp      | 1.51           | 1.30            | 23         | 17          |
| doubled, SCALE_PIX_REP, 16 bpp | 1.41           | 1.10            | 21         | 15          |
| doubled, filtered, 32 bpp      | 2.70           | 2.20            | 40         | 29          |

The filter is nearly free: a quarter of what a bilinear texture costs. A 320 × 240 picture doubled to 640 × 480 at 16 bpp takes about 7 ms on the
II+DVD and 5 ms on the IIC.

**Not explained, and not worth it:** a source width of 0 (one wrong pixel over the whole rectangle), and error diffusion at ARGB8888, which
scales the channels down here as in 3D.

## Colour compare [H]

CLR_CMP_CNTL 0x308, CLR_CMP_CLR 0x300, CLR_CMP_MASK 0x304: drops pixels by a colour. The Mac OS 3D driver makes entry 0 of a CL8 texture transparent with
it (CLR_CMP_CNTL 0x02000005, [rage-mac-suite-results.md](rage-mac-suite-results.md)). pcipoke `device-tests/rage2_compare.py`, run 20261222-095820,
108 cases, `tools/rage2_compare_report.py RUN`: **both cards draw every case the same**, and the rules give every pixel.

A value and CLR_CMP_CLR are compared in the bits set in CLR_CMP_MASK. Bits 2:0 say when the pixel is dropped:

| Function | Drops the pixel when                            |
|----------|-------------------------------------------------|
| 0        | never                                           |
| 1, 3     | always                                          |
| 2        | never; but **always** if the value is the texel |
| 4, 6     | not equal                                       |
| 5, 7     | equal                                           |

Bits 25:24 say which value:

| Source | Value                                                |
|--------|------------------------------------------------------|
| 0      | the destination, in the surface's own format         |
| 1      | the pixel to be written, in the surface's own format |
| 2      | the texel, widened to 8 bits a channel               |
| 3      | nothing: never drops                                 |

- **The pixel to be written** is the one after lighting and blending but before DP_MIX. In a 2D copy or fill it's the source pixel, at ARGB8888 with
  its alpha.
- The destination and the pixel to be written aren't widened at 15 and 16 bits: CLR_CMP_CLR holds the pixel as it is in memory.
- **The texel** is taken before lighting and blending, widened by repeating its top bits; a CL8 texel is its palette colour. **Its alpha counts as 255**
  whatever it is. Shaded draws and the 2D engine never drop by the texel.
- **Filtered textures: SCALE_3D_CNTL bit 9 decides** (86Box calls it NEAREST_TEX_VIS). Set, only the texel at the position counts, the one point
  sampling would draw. Clear, **any** of the four that are filtered drops the pixel. The Mac driver sets it (0x01290285).
- The scaler: bit 9 set, the source pixel closest to the position; clear, any of the four (with a weight of 0 down
  the upper two: seen with a YUV source, [?] others). With SCALE_PIX_REP, the source pixel.
- **The alpha mask doesn't look at bit 9**: always the texel at the position, in the scaler always the source pixel closest.
- A dropped pixel writes no Z, but adds to the diffusion carry. Lines work like trapezoids.
- In the 2D engine it applies to fills and copies.

**DP_MIX applies to 3D pixels** as well (run 20261222-095820, XOR, leave, NOT D OR S and 0, at ARGB8888 and ARGB1555): the pixel after the dither is the source.
DP_WRITE_MASK comes after it.

## The rules against the macrun streams [H]

pcipoke `tools/rage2_render.c` draws from register writes alone by the rules on this page (trapezoids, lines, 2D fills,
copies and host data, textures, Z, mask, colour compare, lighting, fog, blending, dithering, DP_MIX; `tools/rage2_render.py` for other reports);
`tools/macrun_replay.py RUN...` draws every macrun stream with it and compares each surface the card saved, byte for byte.
On run 20261210-135737 (this card) and 20261218-082339 (a PCI RAGE IIC):

| Groups                                                                           | Cases | Exact on both cards                |
|----------------------------------------------------------------------------------|-------|------------------------------------|
| combos, fog, fog2, fog3, fogorder, glblend, init, mipsweep, multitex, multitex2, | 2,481 | all (14 CL8: all but colour)       |
| prims, ptrprobe, state2, tags, tex, texcomp, chroma (CL8 left out)               |       |                                    |
| snap                                                                             | 8     | all, in at least one of seven runs |
| geom                                                                             | 70    | 65, in at least one of seven runs  |

About 270 million pixels walked. The geom and snap cases that miss in one run and not in another are slips (see
"Dithering"); the five never exact in seven runs are the four off-screen ones and any_040, which slip in every run, at a
different place each time. Each slip begins with one pixel whose Z differs. The 14 CL8 cases are right except in colour:
the runs drew them with DAC_CNTL bit 11 clear, so the card shows one fixed entry (see "Texturing").

Rules found on the way (each written up in its section above): where a row's S/T step falls among the lead edge's, the NOT
in a span that runs against the increments, the step down the rows along a span for the mip level, and the alpha mask
taking the texel's alpha away from the blender and fog. A DEC term outside 18 bits (geom edge_cases, -144000) works
through the wrap, as "Trapezoid walk" says.

**Trilinear as the driver draws it.** The only stream that asks for it (mipsweep/int104=2703, GL_LINEAR_MIPMAP_LINEAR:
SCALE_3D_CNTL 0x5E290285, TEX_BLEND_FCN 3, BILINEAR_TEX_EN, mask on, no blending, one pass) never minifies: every pixel is
magnified, so it draws exactly what TEX_BLEND_FCN 2 does (the same surface as mipsweep/base, CRC for CRC). Minified, it
draws level L bilinear and the weight goes nowhere: see "Texturing: filtering and blending between levels".

## Whole pictures from programs [H]

MAME's imacg3 (Mac OS 9, its emulated RAGE IIC) recorded what the driver sent for four pictures, and pcipoke `device-tests/rage2_scenes.py` sent it to the cards (run
20261222-115336, and 20261222-115735 twice a card: straight through, and waiting for the engine after every draw). `tools/rage2_render.c` and MAME's renderer give the
same pictures as each other, colour and Z. The IIC here is a PCI card of a later revision (0x7A) than the iMac rev. A's chip. Pixels that differ from the renderers, in colour, over
the three drawings:

| Picture                                 | 3D draws | II+DVD             | PCI RAGE IIC |
|-----------------------------------------|----------|--------------------|--------------|
| Scrapbook, the dart, one angle          | 1,267    | 0, 2, 0            | 0, 2, 0      |
| Scrapbook, the dart, another angle      | 1,443    | 0, 1, 3            | 1, 1, 2      |
| Nanosaur, rock walls close up           | 433      | stuck, 0, 0        | 0, 0, 0      |
| Nanosaur, the pause menu over the scene | 1,796    | stuck, 0, 0        | 0, 0, 0      |

- **Now and then a pixel that should fail the Z test passes.** Of the six different places where Z differs in the second dart, five hold exactly the colour and Z of a
  later draw that lay behind what was there. On the IIC (218, 50) did so all three times: draw 1308 wrote 0xB673, and 0xB684 from draw 1324 got past Z LESS. All are
  slivers one or two pixels wide, and waiting for the engine between draws doesn't prevent it. As if the test read an old Z [?]. The sixth, (215, 61) on the II+DVD, has a Z
  that no draw gives by the rules [?]. This may be the odd Z pixel that the slips in "Dithering" start with [?]. Not worth emulating.
- The two pixels of the first dart, the same on both cards, have the last draw's Z but not its colour [?].
- **The II+DVD's engine can get stuck if 3D's registers are written while a 2D fill runs.** Drawn 20 times over (runs 20261222-120124 to -120801), it stuck in 27 of 164
  drawings sent straight through, in all four pictures, and in none of 84 that waited for the engine after every draw. See the next section.

**Flaws in these pictures that are the real thing:**

- **Green lines along the tiles of Nanosaur's rock walls.** The bilinear filter reads half a texel past a texture's edge, the chip only wraps, and the opposite edge of
  that texture is grass. Point sampled there are no lines but for a few single points.
- **Dark patches on the dart's blue fins.** Z fighting: a fin is a thin solid, its lit and its dark face a few units of Z apart (0xB156 and 0xB151 at one pixel). The
  driver snaps the corners to quarter pixels, and with Z changing by about 100 a pixel there that moves a face by more than the gap.

## Writing registers during a 2D fill can hang the II+DVD [H]

pcipoke `device-tests/rage2_fill_draw.py`, run 20261222-121115: the Mac OS driver's sequence of fills, 3D set-up and a small shaded trapezoid, 60 times for each variant. How
often the II+DVD's engine got stuck (GUI_ACTIVE set for good, until an engine reset):

| Variant                                                       | Stuck, of 60 |
|---------------------------------------------------------------|--------------|
| as the driver sends it, without waits (fills of 364 × 164)    | 5            |
| **waiting for the engine after the fills**                    | **0**        |
| **no fill**                                                   | **0**        |
| waiting only just before the write that starts the trapezoid  | 6            |
| one fill instead of two                                       | 7            |
| fills 8, 40, 100, 300 rows high                               | 11, 3, 5, 1  |
| fills of 640 × 480                                            | 34           |
| 50 or 200 more register writes before the trapezoid           | 7, 7         |
| SRC_CNTL and source size variations                           | 2 to 7       |
| Z off                                                         | 10           |
| nothing after the trapezoid                                   | 8            |

**The PCI RAGE IIC (rev 0x7A) never stuck**, 0 of 1,080. The iMac rev. A has an earlier revision of the RAGE IIC, which hasn't been tested.

- **It's the fill that doesn't end.** The engine also stays busy if the trapezoid is never started. With Z on, a trapezoid behind it is loaded and never draws. With Z off
  both trapezoids are walked and the engine is still busy afterwards.
- A 2D fill followed at once by the registers of a 3D draw is enough. Which of them does it isn't known [?], nor why the macrun streams, which do the same, never stuck in some
  2,500 cases [?].
- **Wait for GUI_ACTIVE to clear between a fill and 3D set-up.** The Mac OS driver spins until it is clear before a large batch of writes
  ([rage-mac-ati3daccel.md](rage-mac-ati3daccel.md)), so it probably never runs into this, whatever the chip [?]. Nothing for an emulator to do.

## For MAME (and 86Box)

- MAME's `atirageiidvd_device` reports revision 0x3A (marked TODO); the card is **0x9A**. Subsystem at
  power-on is 0000:0000 (the BIOS then writes 1002:4755); MAME hard-codes 1002:6987.
- PLL index wraps at 16 on the II+DVD.
- GEN_TEST_CNTL bit 3 and DAC_CNTL bits 26:24 are read-only on this card.
- TouchMaster's SC_LEFT_RIGHT 0x1FFF3FFF clips everything, in every engine, on both cards (see "Coordinate and scissor fields").
- Engine addresses past the end of VRAM wrap.
- Texturing (above): first-order S/T increments without their low 5 bits at every step, second-order
  terms in full; the 9/8 level rule; CL8 through the DAC
  palette, indexed only while DAC_CNTL bit 11 is set (else entry DAC_MASK AND V, see above); bilinear with a 3-bit fraction, V then U; the alpha mask from
  the point-sampling texel and its alpha's lowest bit; FCN 1 and FCN 3 in eighths of an octave, FCN 1 point sampled with
  alpha from level L + 1 above weight 0, FCN 3 bilinear with its weight as the alpha; FCN 2 and 3 without BILINEAR_TEX_EN
  draw nothing while magnified (but move the carry, filtered); past a non-square map's short side the 4-bit exponent goes
  through a decoder right only for 0 to 10 (row pitch an OR of shifts, see above).
- Z per pixel (above): the plane, truncated, whatever the mode.
- Lighting a texture (above): modulate and decal use the blender's product, after the filter; alpha is never filtered.
- Blending and fog (above): two products T, added and saturated, the same at 16 bpp and then dithered; codes 6/7
  bitwise (source 6/7 = 4/5 on a PCI RAGE IIC); fog is the blend with DP_FRGD_CLR as the destination.
- Alpha writes (above): 3D writes alpha 0, always; alpha is only a blend factor (iterator or texel)
  and, with TEX_AMASK_AEN, a pixel mask. No ARGB4444 destination.
- Lines and points (above): the 2D and 3D engines use DEC differently; a zero error steps while DST_BRES_SIGN is clear;
  DST_LAST_PEL clear leaves the last pixel out; the registers end at the last pixel; both axes' increments count.
- Dithering (above): one quantizer, M(v) plus the ordered rank or a 4-bit carry per channel that runs on
  through everything drawn: the sum of M over every pixel walked so far, mod 16, so a span's start carry
  needs the pixels before it, skipped ones included (with DITHER_INIT set it restarts at every span); blending
  re-dithers.
- A trapezoid takes time on the card (every pixel walked, scissored or not: 1 engine clock untextured, 2 with Z, about 3
  point sampled, 6 bilinear, and a cost for each row, see "Time a pixel, by mode"): a huge off-screen triangle keeps GUI_STAT
  busy for a second. Edge errors wrap at 18 bits.
- A crossed row (edges crossed, X wrapping at 13 bits) draws everything but [trail, lead) that the scissor lets through,
  at negative X and past the pitch too, written at row start + x with no clamp: MAME's second span for such a row is the
  wrapped part, clipped by the scissor only (see "Coordinate and scissor fields").
- From the replay against 86Box (see [rage2dvd-86box.md](rage2dvd-86box.md), "Leads followed"), each
  confirmed on the card's surfaces: the 3D engine's horizontal scissors are 13 bits signed (SC_RIGHT
  0x1FFF clips everything); Y (DST_Y_X, SC_TOP_BOTTOM) is 15 bits signed and rows above 0 still draw,
  their addresses wrapping through VRAM; 3D writes 0 to the alpha bit of 1555 pixels and the alpha
  byte of 8888 ones. A PCI RAGE IIC has the same scissor widths (see
  [rage2c-pci-hardware.md](rage2c-pci-hardware.md)).
- Coordinates and scissors (above): 13 bits signed across, 15 down, in the 2D engine, the 3D engine
  and the scaler; no clipping to the surface's rows; the packed registers read 0; GUI_STAT's scissor
  flags at bits 8–11.
- 3D registers (above): masks, three registers at two addresses, accumulators that ignore writes
  while SCALE_3D_FCN is 0, the edge walk, linear colour/alpha/Z stepping that saturates on the way to
  the pixel, drawn colours and Z clamped (not wrapped) at both ends, S/T walked properly only when
  texturing.
- The front-end scaler (above): 4-bit weights, a signed 21-bit remainder, DP_MIX counts, the blender's alpha from the next source pixel; YUV filtered
  first and converted after.
- Colour compare (above) works in the 3D engine, the scaler and the 2D engine; without it the Mac driver's transparent textures are solid. DP_MIX
  applies in 3D.
- TEX_PALETTE is ignored unless DAC_CNTL bits 10 and 11 are both set.
- Mainline MAME's atirage has no 3D (December 2026). A renderer written from these rules, on a branch, draws all 2,560 macrun streams
  byte-identical to `rage2_render.c` below. 86Box's mach64 3D is compared in [rage2dvd-86box.md](rage2dvd-86box.md).
- A reference: pcipoke `tools/rage2_render.c` (about 670 lines of C) draws every macrun stream as the cards do, slips and
  CL8 colours aside (see "The rules against the macrun streams"). An emulator can be checked against it surface for
  surface, or against the cards' runs with `tools/macrun_replay.py`.

## Open

Closed for now, 2026-12-22. Nothing here is needed to emulate the RAGE II family's 3D engine; the sections named have what is known.

- **Worth a look at a monitor**: whether DAC_CNTL bit 10 makes 15, 16 and 32 bpp screens bypass the DAC's palette, and so the
  gamma table. The Mac driver sets it to draw with CL8 textures, which use the same palette, and leaves it set. A register read can't
  tell.
- **CL8 without DAC_CNTL bit 11**: where V comes from (0xD7 on one boot, 0x53 on another), and why V is 1 with bit 10 alone
  ("Texturing: addressing, mip level, palette").
- **Slips**: what makes the diffusion carry slip, and a pixel that should fail the Z test get drawn, now and then, always in thin slivers.
  A place to start: one pixel of the second dart does it every time on the PCI RAGE IIC ("Dithering", "Whole pictures from programs").
- **The II+DVD's hang**: which register, written during a 2D fill, does it ("Writing registers during a 2D fill can hang the II+DVD").
- **The scaler**: what source format 12 is for; which chroma pair is second when a YUV source is shrunk by more than about 4 with the filter
  on.
- **Dithering at a 32 bpp destination**: the rule. The channels come out scaled down ("Dithering"); the Mac driver turns it off there.
- **Lines**: colour patterns.
- **Times** of lines, of host data and of draws while the CRTC fetches the screen; whether they depend on where the surfaces lie in
  VRAM. FIFO depth, and how GUI_STAT's free count falls while the engine is busy.
- **Not tested, no card**: the 3D RAGE (4754h revision 00), the AGP RAGE IICs (4757h, 4759h, 475Ah), RAGE IIC revision 0x3A (the one the Mac
  driver accepts) and the Rage Pro family.
- Windows' ATI3DCIF on the card (cifrun accepts 0x4755): only if something points at a difference the Mac driver's streams don't show.
