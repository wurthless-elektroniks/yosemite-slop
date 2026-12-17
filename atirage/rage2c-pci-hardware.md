# RAGE IIC PCI on real hardware (pcipoke, 2026-12-17)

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
  [imac-rom-rage-iic-init.md](imac-rom-rage-iic-init.md)). [?] What they control.
- The other block 0 registers and PLLs 0x00–0x0F are as on the II+DVD at power-on.

## The BIOS POST [E], confirmed on the card [H]

Captured as for the II+DVD (run 20261217-140607, `bios_init.txt`) and replayed by pcipoke's `_boot.py`.

- **Clocks.** The ROM's clock table has the II+DVD's layout: reference 1432 (14.32 MHz), reference
  divider 31 (II+DVD 33), then 7500 and 8300 where the II+DVD has 6700 twice. The BIOS programs
  PLL_REF_DIV 0x1F, MCLK_FB_DIV 0xB4 and a post divider of 2: MCLK about 83.1 MHz (II+DVD 66.8 MHz).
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
  board needs it set. [?] Not tested beyond these three.

## Register facts [H]

- **Idle GUI_STAT reads 0x00800000** (II+DVD 0x00300000). Read as bits 25:16, the field the Mac OS
  driver takes its free FIFO count from, that is 0x080 against the II+DVD's 0x030. [?] Whether the FIFO
  is deeper or the field means something else on this chip (run 20261217-163158).
- **DST_X and DST_Y after a 2D fill or a scaler draw** keep the start position (a fill at (3, 2) leaves
  DST_X 3, DST_Y 2; Y 0 with 0x2008 rows leaves DST_Y 0). Not read on the II+DVD (its run read the packed
  DST_Y_X, which reads 0). After a 3D trapezoid, as on the II+DVD: DST_X the lead edge, DST_Y the row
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

  | Cases                                  | n  | What it is                                                                                                                                          |
  |----------------------------------------|----|-----------------------------------------------------------------------------------------------------------------------------------------------------|
  | tex `cl5/cl6_table0/1`, chroma `cl8_*` | 6  | replay artefact: the streams' DAC_CNTL writes are dropped, so each card shows its DAC's power-on palette entry (see rage2dvd-86box.md, "Texturing") |
  | tags `int145=f0f0f0f`                  | 1  | one-off: a white band in the front buffer in one run; both reruns match the II+DVD                                                                  |
  | geom (16), snap (5)                    | 21 | run-to-run variation, on both chips (below)                                                                                                         |
  | texcomp `pixtype3/4_level0–3`          | 8  | open: the IIC draws one image for all 8 in all 5 runs; the II+DVD drew 8 different images for 2 streams                                             |

- **Run-to-run variation.** Between two runs with the same settings, about a quarter of the geom and snap
  cases differ: colour by ±1 in adjacent up/down pairs along spans, in one or two channels, and one or two
  Z pixels per case by unrelated values. Waiting for idle after every draw doesn't remove it, so it isn't
  the host's timing. The colour pattern is the diffusion dither's carry (see rage2dvd-hardware.md,
  "Dithering") starting from a value other than 0 on some spans, different ones each run. The II+DVD's
  two geom runs differ in the same way. Not to be modelled: an emulator should use the deterministic rule.

## Open

- The card's own BIOS result (memory configuration, MCLK, HW_DEBUG) read back after a real POST, to
  confirm the bring-up's choice.
- texcomp pixtype 3/4: rerun on the II+DVD to see whether its images repeat.
- What upsets a span's dither carry and a Z pixel now and then (memory arbitration or refresh?).
- What PLL registers 0x10–0x1F do, and what the GUI_STAT field reads mean.
- HW_DEBUG bit 18 on other SDRAM boards (it looks like a memory-type setting, see above).
