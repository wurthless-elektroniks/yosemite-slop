# RAGE II+DVD on real hardware (pcipoke, 2026-12-10)

What a real RAGE II+DVD PCI card showed in the pcipoke rig: board facts, power-on state, its BIOS init,
what the Mac OS driver and the 3D extension do in MAME's `imacg3` (register trace), and the result of
replaying the macrun suite's RAGE IIC streams on the card. pcipoke itself lives in its own repository;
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
  0x00–0x0F. The iMac IIC FCode's writes to "PLL 0x15–0x17" would hit PLL 5–7 on this chip.
- Power-on PLLs: MPLL_CNTL 0xCC, VPLL_CNTL 0xCC, PLL_REF_DIV 0x24, PLL_GEN_CNTL 0xDF, MCLK_FB_DIV 0xF6,
  PLL_VCLK_CNTL 0x04, PLL_EXT_CNTL 0x05 (MCLK post-divide 32: clocks effectively off until the BIOS runs).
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
| MCLK                                 | 66.8 MHz                  | 83.6 MHz               |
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
- **macrun artefacts:** the extension read-modify-writes DAC_CNTL and CONFIG_STAT0. macrun's fake chip
  read them as 0, so its streams write DAC_CNTL 0x100/0xD00 and CONFIG_STAT0 0x04/0x24; on MAME DAC_CNTL
  stays 0x80010102. Replaying those values on a card could change its memory type.
- macrun's allocator starts at 3 MB of an 8 MB fake VRAM and never frees: back buffers, Z and textures
  sit between 3 and 4.4 MB.
- RenderEnd's copy targets Y 6550, X 256 (macrun's fake window position, an open gap in its model).

## macrun streams replayed on the card [H]

pcipoke `device-tests/rage2_macrun.py`, data from `tools/macrun_to_pcipoke.py` (RAGE IIC, code 0x206,
2,560 cases + a canary fill). Writes below 0x100 other than HW_DEBUG dropped; VRAM offsets from 3 MB
moved down by 2 MB; each case resets the engine, clears VRAM 0–3 MB with an engine fill, zeroes the 3D
registers, applies the driver's inherited state, replays, waits idle and reads back every surface.

- Full run 20261210-135737: **2,559 of 2,561 cases complete**, all drawing; no FIFO overflow. Results:
  per-surface CRC, pixel count, bounding box and crop, logged only (not judged).
  That run's logs are in [rageiidvd-results/](rageiidvd-results/): `results.jsonl`, `summary.json` and
  `failures.jsonl`. The crops (zlib-compressed raw pixels, one file per surface, named
  `macrun_<group>_<case>_<offset>_<x>_<y>_<w>x<h>_<bytes per pixel>.zlib`) are too large for the
  repository and are not included.
- **One engine stall**, the same trapezoid in geom `edge_cases` and `edge_cases_tex`: triangle
  (100,100)–(300,100)–(300,300), DST_Y_X (100,100), LEAD_ERR 0, LEAD_INC 0xC80, LEAD_DEC −0xC80 (45°),
  TRAIL_ERR −1600, TRAIL_INC 0 (vertical), TRAIL_DEC −3200, DST_BRES_LNTH 0x812C80C8 (200 rows, trail X
  300). The engine stops draining its FIFO; an engine reset recovers it. Zero increments alone don't do
  it (other trapezoids with INC 0 complete; the driver sends 299 in the Scrapbook trace). Not checked
  on a real RAGE IIC.

## For MAME (and 86Box)

- MAME's `atirageiidvd_device` reports revision 0x3A (marked TODO); the card is **0x9A**. Subsystem at
  power-on is 0000:0000 (the BIOS then writes 1002:4755); MAME hard-codes 1002:6987.
- PLL index wraps at 16 on the II+DVD.
- GEN_TEST_CNTL bit 3 and DAC_CNTL bits 26:24 are read-only on this card.
- Engine addresses past the end of VRAM wrap.
- The engine can stall on the trapezoid above; an emulator can't, so a replay there will differ from the
  card for those two cases.
- From the replay against 86Box (see [rage2dvd-86box.md](rage2dvd-86box.md), "Leads followed"), each
  confirmed on the card's surfaces: the 3D engine's horizontal scissors are 13 bits signed (SC_RIGHT
  0x1FFF clips everything); Y (DST_Y_X, SC_TOP_BOTTOM) is 15 bits signed and rows above 0 still draw,
  their addresses wrapping through VRAM; 3D writes 0 to the alpha bit of 1555 pixels and the alpha
  byte of 8888 ones. [?] The scissor width may differ on the RAGE IIC.
- MAME's atirage has no 3D; the replay has been compared with 86Box instead, see [rage2dvd-86box.md](rage2dvd-86box.md).

## Open

- What triggers the stall: a probe varying LEAD_ERR (0 / −1), TRAIL_INC (0 / not), TRAIL_ERR's sign and
  whether the edges meet on the last row. Both DECs are negative, so it isn't a walker that can't
  finish. The lead's error is exactly 0 on every row (an exact 45° edge), so the zero-error tie decides
  every row: with DST_BRES_SIGN set (DST_CNTL 0x8822) as 86Box resolves it, the lead steps once a row
  and reaches the trail only after the last row; resolved the other way it steps twice and crosses the
  trail near row 100, crossed edges being a case 86Box skips outright. Add to the probe: the same
  trapezoid cut to 100 rows, DST_BRES_SIGN clear, and a 44° lead (error never 0).
- The scissor width of the 2D engine on the II+DVD (86Box: 14 bits on the GT-B, after the RAGE LT PRO
  guide), and whether the front-end scaler is scissored at all: fills with SC_RIGHT at 0x0FFF, 0x1000,
  0x1FFF, 0x2000 and 0x3FFF, through the 2D engine, a 3D trapezoid and the scaler. The same on a RAGE
  IIC would settle 86Box's TouchMaster II inference (see rage2dvd-86box.md).
- ~~Compare run 20261210-135737 with 86Box's mach64 3D on the same streams.~~ Done: [rage2dvd-86box.md](rage2dvd-86box.md).
- cifrun (Windows ATI3DCIF, which accepts 0x4755) only if the results point at a IIC vs II+DVD difference.
