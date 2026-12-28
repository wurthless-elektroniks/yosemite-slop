# 2D (GUI) engine

All GUI registers are in 0x1400–0x1FFF. They are FIFOed and dword-only
**[M]**. Drivers can write them directly or through CCE Type 0 packets. Most
Mac OS drawing uses CCE Type 3 `CNTL_*` packets, which load the same state
(see [cce-pm4.md](cce-pm4.md)).

## Not the mach64 engine

The Rage 128 2D engine is a new design, not the mach64 / Rage II / Rage Pro
engine with extras. It kept many mach64 register names, at new offsets, which
makes the two look closer than they are. Per ATI's mach64 register guide
(RRG-G02700, covering the 264VT and 3D RAGE):

| | mach64 (Rage II, IIC, Pro) | Rage 128 |
|---|---|---|
| Pixel logic | A mono mask picks the foreground or the background side. Each side has its own source (colours, host data, blit source, pattern registers) and its own 2-operand mix (DP_FRGD_MIX / DP_BKGD_MIX, 16 boolean codes) | One ROP3 over pattern, source and destination |
| Patterns | PAT_REG0/1 8×8 mono and small colour patterns, selected as a source | Brushes (mono 8×8 / 1×8 / 32×1 / 32×32, colour, solid) |
| Colour compare | One function, one colour, one mask. CLR_CMP_SRC picks the destination, the 2D source or the texel | Separate source and destination functions and colours, a flip function and a HILITE mode (see below) |
| Commands | Register writes, or bus-master streams of register writes | Register writes, or CCE PM4 packets |

What carried over: the pixel datatype codes (2 = 8 bpp, 3 = 1555, 4 = 565,
6 = 8888, 7 = 332, 8 = Y8, 11 = YUV 4:2:2, 14 = AYUV, 15 = 4444), and the
polarity of compare functions 4 and 5. A mach64 operation with different
foreground and background mixes has no single ROP3 equivalent, and a ROP3 that
uses all three operands has no mach64 equivalent. A working mach64 2D
emulation says nothing about Rage 128 2D behaviour, even for the same Mac
application: the two cards have different Mac OS drivers.

## Status and synchronisation

### GUI_STAT 0x1740 **[M]**

| Bits | Field |
|------|-------|
| 11:0 | GUI_FIFOCNT: free FIFO entries, 0x40 at reset |
| 16 | PM4 busy |
| 17 | MICRO busy |
| 18 | FPU busy |
| 19 | VC busy |
| 20 | IDCT busy |
| 21 | ENG_EV busy |
| 22 | SETUP busy |
| 23 | EDGEWALK busy |
| 24 | ADDRESSING busy |
| 25 | ENG_3D busy |
| 26 | ENG_2D_SM busy |
| 27 | ENG_2D busy |
| 28 | GUI_WB busy |
| 29 | CACHE busy |
| 31 | GUI_ACTIVE (OR of all the busy bits) |

An emulator that finishes every operation at once can return 64 here (all
free, idle).

ATI's idle test **[S]**: wait until GUI_FIFOCNT reads 64, then until
GUI_ACTIVE clears, then flush the pixel cache. An empty FIFO alone doesn't
mean an idle engine. The FIFO has 64 entries; check for free entries before
every FIFOed write or read.

### Soft reset **[H]**

The XFree86 r128 sequence (force the GUI clocks on in MCLK_CNTL, pulse
GEN_RESET_CNTL SOFT_RESET_GUI, restore both) leaves the engine idle with 64
free FIFO entries. It **changes no readable 2D register**: state written
before the reset reads back the same afterwards.

### FLUSH_1..FLUSH_7 0x1704–0x171C **[M]**

FLUSH_1 blocks FIFOed writes until the level-1 engines are idle. Drivers use
these as pipeline barriers:

- Mac OS 9 writes FLUSH_7 = 0 after every PC_GUI_CTLSTAT purge.
- On chip family 0x500 **only**, Mac OS 9 writes FLUSH_1 = 0 **35 times before
  every primitive**. This looks like an erratum workaround **[D]**.

### WAIT_UNTIL 0x1720 **[M]**

Stalls the engine until **all** the selected conditions hold (AND).

| Bit | Condition |
|-----|-----------|
| 0 | CRTC_OFFSET (flip done) |
| 1 | RE_CRTC_VLINE |
| 2 | FE_CRTC_VLINE |
| 3 | CRTC_VLINE |
| 4–7 | BM_VIP0–3_IDLE |
| 8 | BM_VIDCAP_IDLE |
| 9 | BM_GUI_IDLE |
| 10 | CMDFIFO (needs the entry count in 26:20) |
| 11 | OV0_FLIP |

Values seen from drivers: 0x1, 0x2, 0x4, 0x8 and 0x400, plus bit 31 for the
CRTC2 versions **[D]**. The emulation stalls on bits 0–3, 7 and 10.

On the card **[H]**, the same for writes through the CCE and direct ones:

- A wait holds back everything behind it in the command FIFO. GUI_STAT bit 21
  (ENG_EV_BUSY) is set meanwhile. The FIFOs keep filling: the 64-entry command FIFO
  first, then the CCE's. Registers below 0x1000 written directly still take effect.
- "All" means **in the same line**. 0x6 (start and end of the window) and 0xC (end,
  and being inside) never finish. 0xA is the same as 0x2.
- Bits 1 and 2 need an edge **after** the wait starts, and each edge ends one wait
  only. The start comes when the raster reaches the window's first line, the end
  one line after its last. Bit 3 goes straight through if the raster is inside.
- What counts as inside has a catch, see CRTC_GUI_TRIG_VLINE in
  [display.md](display.md).
- Bit 0 waits while a flip is pending, and not at all without one. Combined with a
  raster bit, that has to hold in a line after the flip.
- Bit 10 waits until as many entries as the count are in the command FIFO behind it.
  A count above 64 never finishes.
- Bit 7 waits for GUI DMA through 0x0A50, and bits 4, 5, 6, 8 and 9 don't.
- None of the other bits stalled with bus mastering and the overlay off. Bits 12–19
  and 27–31 read back 0, so bit 31 does nothing on this card.
- A wait that can't finish ends when the window is moved so that it can, or with a
  GUI soft reset, which drops what's in the FIFO.

The guide **[S]** describes the overlay interlock behind bit 11: with
OV0_STALL_GUI_UNTIL_FLIP set, unlocking the overlay registers drops an
OV0_SURFACE_IS_FREE signal until the next vblank flip. The wait tests the
level, not an edge: if the surface is already free there is no stall.

### Pixel cache **[M]**

`PC_GUI_CTLSTAT` 0x1748 and `PC_NGUI_CTLSTAT` 0x184:

| Bits | Field |
|------|-------|
| 1:0 | FLUSH_GUI |
| 3:2 | RI_GUI |
| 5:4 | FLUSH_NONGUI |
| 7:6 | RI_NONGUI |
| 8 | PURGE_GUI (self-clearing) |
| 9 | PURGE_NONGUI (self-clearing) |
| 24 | DIRTY (status) |
| 25 | PURGE_DOPURGE |
| 26 | FLUSH_DOFLUSH |
| 27 | BUSY_INIT |
| 28 | BUSY_FLUSH |
| 29 | BUSY_GUI |
| 30 | BUSY_NGUI |
| 31 | BUSY |

Mac OS 9 starts each 3D context with PC_GUI_CTLSTAT = 0x100 (PURGE_GUI)
**[D]**.

`PC_GUI_MODE` 0x1744 and `PC_NGUI_MODE` 0x180 hold static setup **[M]**. Mac
OS X writes 0x122 to 0x1744 **[D]**.

`GUI_SCRATCH_REG0–5` 0x15E0–0x15F4 are FIFOed scratch registers **[M]**. Mac
OS X writes a fence stamp to SCRATCH_REG0 after each command buffer **[D]**.

## DP_GUI_MASTER_CNTL (GMC) 0x146C **[M]**

This one register sets most of the operation. It is an alias for fields of
DP_DATATYPE and DP_MIX, plus "load default" controls.

| Bits  | Field                 | Notes                                                             |
|-------|-----------------------|-------------------------------------------------------------------|
| 0     | SRC_PITCH_OFFSET_CNTL | 0 = load SRC offset/pitch from DEFAULT_OFFSET/DEFAULT_PITCH       |
| 1     | DST_PITCH_OFFSET_CNTL | 0 = load DST offset/pitch from defaults                           |
| 2     | SRC_CLIPPING          | 0 = source scissor = DEFAULT_SC_BOTTOM_RIGHT (all 14 bits) **[H]** |
| 3     | DST_CLIPPING          | 0 = destination scissor = (0,0)–DEFAULT_SC_BOTTOM_RIGHT **[H]**   |
| 7:4   | BRUSH_DATATYPE        | → DP_DATATYPE 11:8                                                |
| 11:8  | DST_DATATYPE          | → DP_DATATYPE 3:0                                                 |
| 13:12 | SRC_DATATYPE          | → DP_DATATYPE 17:16                                               |
| 14    | BYTE_PIX_ORDER        | → DP_DATATYPE 30. 1 = LSB first for mono data                     |
| 15    | CONVERSION_TEMP       | → DP_DATATYPE 31 **[H]**                                          |
| 23:16 | ROP3                  | → DP_MIX 23:16                                                    |
| 26:24 | DP_SRC_SOURCE         | → DP_MIX 10:8                                                     |
| 27    | GMC_3D_FCN_EN         | 0 clears SCALE_3D_FN **[H]** (and Z_EN, STENCIL_EN **[M]**)       |
| 28    | CLR_CMP_CNTL_DIS      | 1 loads CLR_CMP_CNTL = 0 **[H]** (see below)                      |
| 29    | AUX_CLIP_DIS          | 1 clears the AUX_SC_CNTL enable bits **[H]** (see below)          |
| 30    | WR_MSK_DIS            | 1 loads DP_WRITE_MASK and CLR_CMP_MSK = 0xFFFFFFFF **[H]**        |
| 31    | LD_BRUSH_Y_X          | A BRUSH_Y_X dword is present in the PM4 packet. Reads 0 **[H]**   |

The mapping into DP_DATATYPE / DP_MIX bit positions is the one in
r128_reg.h **[D]**, and the card does it that way in both directions **[H]**:

- Writing the GMC sets the DP_DATATYPE and DP_MIX fields.
- Writing DP_DATATYPE or DP_MIX changes what the GMC reads.
- Reading the GMC rebuilds bits 26:4 from DP_DATATYPE and DP_MIX. Bits 3:0
  and 30:27 read as last written, and bit 31 reads 0.

A GMC write reloads the defaults *at the time of the write* **[H]**: changing
DEFAULT_OFFSET, DEFAULT_PITCH or DEFAULT_SC_BOTTOM_RIGHT afterwards doesn't
move the next fill or blit.

### Bits 27–30 are loads, not switches **[H]**

The "_DIS" bits act like bits 0–3: writing the GMC with one set loads the
"off" value into the corresponding register, and register writes **after**
the GMC still take effect. They don't switch the write mask, the colour
compare or the aux scissors off for the operations that follow. Measured one
bit at a time and in every combination:

- **Bit 28** sets CLR_CMP_CNTL to 0, every field (CLR_CMP_SRC included). It
  doesn't touch CLR_CMP_MSK or the compare colours.
- **Bit 29** clears the AUX_SC_CNTL enable bits (0, 2 and 4). The mode bits
  and the rectangles stay.
- **Bit 30** sets **both** DP_WRITE_MASK and CLR_CMP_MSK to 0xFFFFFFFF.
- **Bit 27 clear** (GMC_3D_FCN_EN = 0) clears MISC_3D_STATE_CNTL_REG
  SCALE_3D_FN (bits 9:8), so every 2D GMC write leaves 3D switched off.
  Z_STEN_CNTL_C doesn't change; where Z_EN and STENCIL_EN live isn't known.

The guide **[S]** got bits 29 and 30 right (it said bit 28 clears only the
compare function fields). The emulation once reset the compare mask from bit
28. Mac OS 9 depends on the load behaviour **[D]**. The ATI Graphics
Accelerator highlights the text of an icon name being edited with four
fills. Each sends a GMC with bits 28 and 30 set, then the write mask and
colour compare state it draws with, in the same indirect buffer. The mask
reset that makes the name come out as the Finder shows it (black text on the
highlight colour) comes from bit 30. See [mac-drivers.md](mac-drivers.md).

### The 3D context copies load the 2D state

Writing DST_PITCH_OFFSET_C (0x1C80), DP_GUI_MASTER_CNTL_C (0x1C84),
SC_TOP_LEFT_C (0x1C88) or SC_BOTTOM_RIGHT_C (0x1C8C) also loads the 2D
engine's DST_PITCH_OFFSET, GMC, SC_TOP_LEFT or SC_BOTTOM_RIGHT **[D] [H]**,
with every side effect of a plain write: the GMC copy does the bit 0–3 and
27–30 loads and sets DP_CNTL bits 0, 1 and 15. It works the same with
SCALE_3D_FN 0 or 2: the 3D register protection doesn't cover these four.
All four are write-only; they read 0 **[H]**.

The Mac OS X accelerator sets up all of its 2D work through these four
registers and never writes DP_GUI_MASTER_CNTL itself (it soft-resets the GUI
engine when the kext starts). Without the alias, every rectangle it draws has
destination datatype 0, and the screen stays at the boot grey while the OS
runs underneath.

2D writes reach the context copies as well: the registers exist only once
**[H]** (pcipoke `rage128_3d_pipe.py`, run 20261227-173626). A 2D write of the
destination, datatype, ROP, a scissor or the write mask moves what 3D draws,
and a GMC with bit 27 clear turns 3D drawing off.

| Register                         | Notes                                                                                      |
|----------------------------------|--------------------------------------------------------------------------------------------|
| `DEFAULT_OFFSET` 0x16E0          | Bytes. Keeps bits 25:4 only, so 0x8004 draws at 0x8000 **[H]**                             |
| `DEFAULT_PITCH` 0x16E4           | 10 bits, units of 8 pixels. Bit 16 is the default tile flag: a GMC default load copies it into DST_PITCH / SRC_PITCH bit 16 **[H]** |
| `DEFAULT_SC_BOTTOM_RIGHT` 0x16E8 | Right in 13:0, bottom in 29:16 (14 bits each read back **[H]**, loaded whole by the GMC, 14-bit signed like every scissor edge **[H]**). Reset 0x1FFF_1FFF **[A]**; ATI's engine set-up writes that value **[S]** |

### Destination datatypes **[M]**

| Value | Format | Bytes/pixel |
|-------|--------|-------------|
| 2 | 8 bpp (palettised) | 1 |
| 3 | ARGB 1555 | 2 |
| 4 | RGB 565 | 2 |
| 5 | 24 bpp | 3 |
| 6 | ARGB 8888 | 4 |
| 7 | RGB 332 | 1 |
| 8 | Y8 | 1 |
| 9 | RGB8 (8-bit grey) | 1 |
| 11 | VYUY 4:2:2 | 2 |
| 12 | YVYU 4:2:2 | 2 |
| 14 | AYUV 4:4:4 | 4 |
| 15 | ARGB 4444 | 2 |

Types 7–15 are 3D only **[M]**.

`DP_DATATYPE` 0x16C4 **[P]**: destination datatype in 3:0, brush datatype in
11:8, source datatype in 17:16, HOST_BIG_ENDIAN_EN in 29, BYTE_PIX_ORDER in 30,
CONVERSION_TEMP in 31. `DP_MIX` 0x16C8 **[P]**: DP_SRC_SOURCE in 10:8, ROP3
in 23:16. On the card those are the only bits that read back
(0xE003_0F0F and 0x00FF_0700) **[H]**.

The 2D engine draws datatypes 2, 3, 4 and 6 (8, 15, 16 and 32 bpp) as
expected, with fills, ROPs and brushes checked in all four **[H]**. Datatype 5
(24 bpp) works too, with 3-byte little-endian pixels: fills, ROPs, the write
mask, blits in every direction, lines, line patterns and host data behave as
at the other depths **[H]**. Wherever a source or a compare is involved,
though, the engine seems to run 24 bpp as 8 bpp with three bytes a pixel
**[H]**: colour compare and mono expansion from memory work **per byte**, and
colour brushes take 4 bytes a brush pixel. See the sections on each
([24 bpp differences](#24-bpp-differences-h) collects them).

### Source datatypes

| Value | Meaning |
|-------|---------|
| 0 | Mono, foreground/background (DP_SRC_FRGD_CLR 0x15D8 / DP_SRC_BKGD_CLR 0x15DC) |
| 1 | Mono, foreground / leave alone (clear bits don't draw) |
| 3 | Colour, same format as the destination |

These are as in r128_reg.h **[D]**, and as in the guide's packet chapter, which
calls 2 reserved **[S]**. The guide's engine set-up table gives 2 as colour
instead; it contradicts itself.

Mono data can come from host data or from memory. For a memory source, see
"Mono expansion from memory" under Rectangles and blits.

### DP_SRC_SOURCE **[M]**

| Value | Source |
|-------|--------|
| 2 | Memory (SRC_OFFSET/PITCH, SRC_X/Y) |
| 3 | Host data |
| 4 | Host data, byte-aligned (each row starts on a fresh byte) |

These are ignored when SCALE_3D_FCN ≠ 0.

## Surfaces, pitch and coordinates

| Register                                             | Notes                                                                                                         |
|------------------------------------------------------|---------------------------------------------------------------------------------------------------------------|
| `DST_OFFSET` 0x1404, `SRC_OFFSET` 0x15AC             | Byte offsets. DST_OFFSET keeps bits 25:4 only **[H]**                                                         |
| `DST_PITCH` 0x1408, `SRC_PITCH` 0x15B0               | 10 bits, units of **8 pixels**. Bit 16 = tiled **[H]**. DST_PITCH bits 18:17 multiply the destination pitch (below) **[H]**; SRC_PITCH keeps only bit 16 **[H]** |
| `DST_PITCH_OFFSET` 0x142C, `SRC_PITCH_OFFSET` 0x1428 | Combined form: offset in 20:0, pitch in 30:21 (pixels/8), tile in bit 31, which sets PITCH bit 16 **[H]**. Write-only: reads 0 **[H]** |

The manual contradicts itself on the units of the packed offset. The DST
description says 32-byte aligned; the SRC description says 64-bit words.
On the card both are **32-byte units** (`offset = field << 5`) **[H]**:

- a fill through DST_PITCH_OFFSET lands at the field × 32;
- blits read their source at the SRC_PITCH_OFFSET field × 32.

**Every pitch is rounded down to a multiple of 16 bytes** **[H]**. That holds
for the source, destination and default pitches alike. The byte pitch is
`(units × 8 × bytes per pixel) & ~15`. Only 8 bpp is affected: an odd unit
count loses 8 bytes per row, so 3 units draw at 16 bytes per row and 5 units
at 32.

**Tiled surfaces** **[H]**: PITCH bit 16 selects the tiled layout in
[pci-and-apertures.md](pci-and-apertures.md) (64×16-byte tiles, every
other tile row swapped in a base- and pitch-dependent way). The engine
uses the rounded pitch for it too. DP_CNTL's DST_X_TILE / DST_Y_TILE
(bits 3/4) change nothing **[H]**.

**DST_PITCH bits 18:17** multiply the destination pitch **[H]**: 1 → ×2,
2 → ×4, 3 → ×1, for tiled and linear destinations alike at 8, 16 and 32 bpp
(the tile stride and swap then follow the multiplied pitch). They are
**sticky**: only a DST_PITCH write changes them. DST_PITCH_OFFSET writes,
GMC default loads and an engine soft reset leave them alone (the first two
set bit 16 only). No driver seen sets them; drawing every second or fourth
line of a surface (fields, say) is the obvious use.

At 24 bpp the pitch is taken as units of 8 *bytes* rather than 8 pixels
**[H]**, and the 16-byte rounding applies there too: 3, 5, 9, 25 and 27 units
draw at 16, 32, 64, 192 and 208 bytes per row **[H]**.

The guide **[S]** asks software for pitches that the card's rounding leaves
alone: a multiple of 8 pixels *and* of 16 bytes, which is a multiple of 16
pixels at 8 bpp and 128 pixels for mono bitmaps. For 24 bpp it multiplies the
pixel pitch by 3. It also asks for 128-byte multiples so the chip can use
block writes.

Coordinates are signed 16-bit. There are many aliases, which differ in
packing and in whether they start the operation:

| Register | Packing | Starts op? |
|----------|---------|-----------|
| `DST_X` 0x141C / `DST_Y` 0x1420 / `SRC_X` 0x1414 / `SRC_Y` 0x1418 | single | no |
| `DST_Y_X` 0x1438, `SRC_Y_X` 0x1434 | Y in 31:16, X in 15:0 | no |
| `DST_X_Y` 0x1594, `SRC_X_Y` 0x1590 | X in 31:16, Y in 15:0 | no |
| `DST_X_SUB` 0x15A4 / `DST_Y_SUB` 0x15A8 | 1/16-pixel units **[A]** | no |
| `DST_WIDTH` 0x140C | | no |
| `DST_HEIGHT` 0x1410 | | **yes** |
| `DST_HEIGHT_WIDTH` 0x143C, `_8` 0x158C, `_BW` 0x15B4 | H in 29:16, W in 13:0 | **yes** |
| `DST_WIDTH_HEIGHT` 0x1598 | W in 29:16, H in 13:0 | **yes** |
| `DST_HEIGHT_Y` 0x15A0 | H in 29:16, Y in 15:0 | **yes** |
| `DST_WIDTH_X` 0x1588, `DST_WIDTH_X_INCY` 0x159C | W in 29:16, X in 15:0 | **yes** |

DST_X, DST_Y and the separate scissors keep 14 bits **[H]**. The packed
write-only forms DST_Y_X, SC_TOP_LEFT and SC_BOTTOM_RIGHT read 0, and their
writes load the separate registers **[H]**.

**Fills and blits leave DST_X, DST_Y, SRC_X and SRC_Y unchanged** **[H]**.
This was checked after solid fills in every depth with both size triggers, and
after 256 blits. **Host data rectangles leave them unchanged too** **[H]**: in
every depth, mono and colour, every direction, complete or cut short. An
earlier assumption had DST_Y moving on by the rectangle's height (after the
last row for host data), which is wrong.

### DP_CNTL 0x16C0 **[P]**

| Bit | Field |
|-----|-------|
| 0 | DST_X_DIR (1 = left to right) |
| 1 | DST_Y_DIR (1 = top to bottom) |
| 2 | DST_Y_MAJOR (lines) |
| 3 / 4 | DST_X_TILE / DST_Y_TILE: no effect on 2D drawing **[H]** |
| 5 | DST_LAST_PEL: draw the last pixel of a line |
| 6 | Trapezoids: trail edge X direction (1 = left to right) **[D]** (Linux aty128.h; the [P] table doesn't name it) |
| 7 | Trapezoids: fill direction (1 = left to right) **[D]**. [P] calls it TRAIL_FILL_DIR |
| 8 | BRES_SIGN |
| 9 | DP_CULL_TRI. aty128.h calls it DST_HOST_BIG_ENDIAN_EN **[D]** |
| 15 | POLY_LINE |
| 16 | DP_RASTER_STALL |
| 17 | DP_TRI_DIS |
| 18 | DP_POLY_EDGE |
| 22:19, 27:23, 31:28 | ANTI_ALIAS_INV_DMAJOR, ANTI_ALIAS_SHIFT, ANTI_ALIAS_SLOPE |

The emulation uses bits 0–2, and for lines 5 (DST_LAST_PEL), 8 (BRES_SIGN)
and 15 (POLY_LINE) (see Bresenham lines). The trapezoid and anti-aliasing
bits aren't modelled (see Trapezoids).

A DP_GUI_MASTER_CNTL write, or one to DP_GUI_MASTER_CNTL_C, sets bits 0, 1
and 15: both directions forwards, and POLY_LINE **[H]**. A reverse-direction
copy or a line therefore writes DP_CNTL after the GMC.

On the Rage 128 GL only bits 8:0, 15, 16 and 17 read back **[H]**. Bit 18 and
the anti-aliasing fields don't, so they may be Rage 128 Pro additions.

With right-to-left or bottom-to-top directions, DST_X/DST_Y (and SRC_X/SRC_Y
for blits) give the **far corner**: the rightmost column or the bottom row
that is drawn first **[H]**.

Alias `DP_CNTL_XDIR_YDIR_YMAJOR` 0x16D0 packs the same three bits at 31 (X
dir), 15 (Y dir) and 2 (Y major).

Overlapping screen-to-screen copies need the directions chosen by the driver
(or by the CCE microcode for BITBLT_MULTI, see the CCE notes).

## Scissors

| Register | Notes |
|----------|-------|
| `SC_LEFT` 0x1640, `SC_RIGHT` 0x1644, `SC_TOP` 0x1648, `SC_BOTTOM` 0x164C | Inclusive |
| `SC_TOP_LEFT` 0x16EC, `SC_BOTTOM_RIGHT` 0x16F0 | Packed (Y in 31:16, X in 15:0) |
| `SRC_SC_RIGHT` 0x1654, `SRC_SC_BOTTOM` 0x165C, `SRC_SC_BOTTOM_RIGHT` 0x16F4 | Source scissor |

All the edges are inclusive, both for the main scissor (GMC DST_CLIPPING set)
and for the default scissor (DEFAULT_SC_BOTTOM_RIGHT) **[H]**.

Every scissor edge, main, source, default and aux, is a **14-bit signed**
value **[H]**: 0x2000–0x3FFF are negative, so a right or bottom edge of 0x3FFF
(−1) clips everything, and a left edge of 0x3FF0 (−16) clips nothing. Only the
low 14 bits of each edge read back. 0x1FFF is the largest positive edge,
which is why the default scissor resets to it.

Negative coordinates are never drawn **[A]**.

The source scissor works like the destination scissor, applied to the source
position **[H]**. It is SRC_SC_BOTTOM_RIGHT with GMC SRC_CLIPPING set,
DEFAULT_SC_BOTTOM_RIGHT otherwise. A source pixel outside it, or at a negative
coordinate, leaves its destination pixel alone.

The source scissor only matters when the ROP actually uses the source **[H]**.
A memory-source rectangle whose ROP has no S term draws like a fill. It
ignores SRC_X/SRC_Y and the source scissor completely. The Mac OS 9
accelerator depends on this **[D]**. It paints with DP_SRC_SOURCE = memory and
ROP 0xF0 (PATCOPY), and leaves SRC_X/SRC_Y wherever the last blit ended. If
those stale source coordinates were clipped against SRC_SC_BOTTOM_RIGHT, later
fills would come out short. The colour compare is the exception (see below).

### Auxiliary scissors (AUX_SC_CNTL 0x1660, AUXn_SC_* from 0x1664)

Three extra rectangles: AUX1 at 0x1664, AUX2 at 0x1674, AUX3 at 0x1684. Each
has LEFT, RIGHT, TOP and BOTTOM in consecutive dwords.

In AUX_SC_CNTL, rectangle *i* has an enable bit at 2·*i* and a mode bit at
2·*i*+1. Only bits 5:0 read back **[H]**. Measured with fills **[H]**:

- **Mode 0 (OR):** the pixel must be inside at least one enabled OR
  rectangle.
- **Mode 1 (NAND):** the pixel must be outside every enabled NAND rectangle.
- Both apply on top of the main scissor. The edges are inclusive, and a
  rectangle with LEFT > RIGHT holds nothing.
- The rectangle registers keep 14 bits each, signed like every scissor edge.
- GMC bit 29 clears the three enable bits and leaves the modes and the
  rectangles alone.

The Linux DRM uses them for cliprects **[D]**.

## Brushes (patterns)

| Register | Notes |
|----------|-------|
| `DP_BRUSH_FRGD_CLR` 0x147C, `DP_BRUSH_BKGD_CLR` 0x1478 | Brush colours |
| `BRUSH_DATA0–63` 0x1480–0x157C | Pattern data **[M]** |
| `BRUSH_Y_X` 0x1474 | Pattern origin **[M]**. Bits 4:0, 12:8 and 20:16 read back **[H]** |
| `BRUSH_SCALE` 0x1470 | Pixels per BRUSH_X step in 7:0 (3D lines only, 0 = 256); start in 15:8 **[M]**. Bits 15:0 read back; no effect on 2D lines **[H]** |

### Brush types (GMC 7:4)

The manual **[M]** lists 0/1, 4–10, 12, 13 and 15. The card also draws
codes 2, 3 and 11, which the manual leaves out **[H]**. The guide **[S]** lists
them, names 2/3 and 11 as 8×1 (8 columns by 1 row) and 4/5 and 12 as 1×8,
and recommends 2/3, 6/7 and 11 for patterned lines.

| Value | Brush                                                              | Source  |
|-------|--------------------------------------------------------------------|---------|
| 0 / 1 | 8×8 mono, FG/BG or FG/leave-alone                                  | [M] [H] |
| 2 / 3 | 8×1 mono: one row of 8 pixels                                      | [S] [H] |
| 4 / 5 | 1×8 mono: one **column** of 8 pixels                               | [M] [H] |
| 6 / 7 | 32×1 mono (also used for line styles)                              | [M] [H] |
| 8 / 9 | 32×32 mono (the OpenGL polygon stipple, see 3D)                    | [M] [H] |
| 10    | 8×8 colour                                                         | [M] [H] |
| 11    | 8×1 colour: one row of 8 pixels                                    | [S] [H] |
| 12    | 1×8 colour: one **column** of 8 pixels                             | [M] [H] |
| 13    | Solid (DP_BRUSH_FRGD_CLR)                                          | [M] [H] |
| 14    | Not a usable brush (see below)                                     | [H]     |
| 15    | "None" for the PM4 parser. Draws the same as 14 when used directly | [M] [H] |

Odd mono types leave background pixels alone.

### Data layout and origin **[H]**

Measured with PATCOPY fills, at 32 bpp (8×8 mono also at 8 bpp, colour
brushes in every depth). The Mac OS 9 and NT drivers' output fits it.

- **Origin:** BRUSH_Y_X holds X in bits 4:0 and Y in bits 12:8. Bits 20:16
  are ignored by rectangles; they are the line pattern pointer (see
  Bresenham lines) **[S] [H]**. For rectangles the pattern is aligned to the
  **screen**, not the rectangle: pixel (*x*, *y*) uses pattern column *x* +
  BRUSH_X and row *y* + BRUSH_Y, wrapped to the brush size. Lines read every
  brush along the line instead.
- **8×8 mono:** 8 bytes in BRUSH_DATA0–1, one byte per row. Row *r* is byte
  (*r* & 3) of dword *r* >> 2. Bit order within each byte follows
  BYTE_PIX_ORDER (MSB first by default).
- **8×1 mono:** byte 0 of BRUSH_DATA0, indexed by column, same bit order.
- **1×8 mono:** byte 0 of BRUSH_DATA0, indexed by **row**: bit (*y* +
  BRUSH_Y) & 7 decides the whole row. The manual's name reads as width × height.
- **32×1 and 32×32 mono:** one dword per row (BRUSH_DATA0 for 32×1,
  BRUSH_DATA*r* for row *r* of 32×32). Pixel *i* of a row is in byte *i* >> 3
  of the dword, and **the bit order applies per byte**: MSB first takes bit 7
  − (*i* & 7) of that byte, LSB first takes bit *i* & 7. So MSB first, the
  leftmost pixel is dword bit 7, not bit 31.
- **Colour brushes:** packed pixels at the destination depth, little-endian
  through BRUSH_DATA. 8×8 takes pixel *row* × 8 + *column*, 8×1 pixel
  *column*, and 1×8 pixel *row*. **At 24 bpp each brush pixel takes 4 bytes**
  (the low 3 used), as at 32 bpp, so an 8×8 colour brush fills all 64
  registers **[H]**.
- **At 24 bpp the columns count from the rectangle's left edge rounded down
  to 8 pixels**: pixel *x* uses column *x* − (left & ~7) + BRUSH_X **[H]**.
  Only the 32-pixel brushes (32×1, 32×32) can tell; the 8-wide ones come out
  screen-aligned anyway. Rows are screen-aligned as at every depth. Measured
  left to right only.
- **Codes 14 and 15** don't draw a pattern anyone would use. At 32 bpp with
  origin 0, each pixel is BRUSH_DATA*n* ORed with the 8×8 colour pixel
  [*n*][(*x* − rectangle left) & 7], where *n* = *y* & 7. That looks like two
  brush decoders driving the bus at once. How the origin applies is unknown.
  The emulation doesn't model this.

The 3D polygon stipple is another matter. Mac OS 9's RAVE engine writes the
stipple origin's Y in bits 20:16, where it does nothing: 3D goes by the same fields as
2D **[H]** (see the 3D notes).

## ROP3 and the pixel write

The ROP3 code works the usual Windows way: bit (P<<2 | S<<1 | D) of the code
is the result for that combination of pattern, source and destination. All
256 are valid, and all 256 match that rule on the card **[H]**. Useful ones:
0xCC SRCCOPY, 0xF0 PATCOPY, 0xAA (no-op, D), 0x66 XOR, 0x5A PATINVERT.

What the emulation does per pixel, in order:

1. Destination scissor, then the aux scissors.
2. Pattern. A leave-alone mono bit stops here.
3. Colour compare (CLR_CMP_CNTL; GMC bit 28 only loads it, see above).
4. ROP3.
5. Write mask (`DP_WRITE_MASK` 0x16CC; GMC bit 30 only loads it).
6. Write.

The write mask behaves as expected in every depth **[H]**: only the bits set
in DP_WRITE_MASK change.

### Colour compare

`CLR_CMP_CNTL` 0x15C0. Only bits 2:0, 10:8 and 25:24 read back **[H]**.

| Bits  | Field                                                                 |
|-------|-----------------------------------------------------------------------|
| 2:0   | CLR_CMP_FN_SRC: source function, against CLR_CMP_CLR_SRC **[P]**      |
| 10:8  | CLR_CMP_FN_DST: destination function, against CLR_CMP_CLR_DST **[P]** |
| 25:24 | CLR_CMP_SRC: which functions apply (below) **[H]**                    |

The Rage 128 Pro guide **[P]** describes CLR_CMP_SRC as what the source
function tests: "Src and Dst", and a "HILITE" mode with a CMP_EQ_FLIP function
7. The Rage 128 GL does none of that. CLR_CMP_SRC picks which of the two tests
apply, as the field does on the Radeon **[H]**:

| CLR_CMP_SRC | A pixel is written when         |
|-------------|---------------------------------|
| 0           | the destination function passes |
| 1           | the source function passes      |
| 2           | both pass                       |
| 3           | always (no test)                |

Functions **[H]**:

| Value      | As the source function | As the destination function |
|------------|------------------------|-----------------------------|
| 0          | Always passes          | Always passes               |
| 1          | Never passes           | Never passes                |
| 4          | Passes when equal      | Passes when equal           |
| 5          | Passes when not equal  | Passes when not equal       |
| 2, 3, 6, 7 | Always passes          | Never passes                |

So function 7 doesn't flip anything on this chip. ATI's software development
guide **[S]** still documents function 7 as the flip (XOR the source with the
mono foreground colour) and CLR_CMP_SRC 3 as reserved. The card is what
counts here.

What gets compared **[H]**:

- The destination function tests the destination pixel against
  CLR_CMP_CLR_DST.
- The source function tests the **memory source pixel** at SRC_X/SRC_Y
  against CLR_CMP_CLR_SRC. The source position steps along with the
  destination. A fill reads it too, even with a ROP that doesn't use the
  source. That's the one place a fill looks at SRC_X/SRC_Y. Only
  DP_SRC_SOURCE = memory has been tried. The emulation doesn't clip that read
  against the source scissor **[A]**.
- Only the pixel's own bits are compared. At 8 bpp that's bits 7:0 of the
  pixel, the compare colours and the mask.
- **At 24 bpp the compare works per byte** **[H]**: each byte of the
  destination pixel is tested against the same byte of the compare colour
  under the same byte of the mask, and that byte alone is written or kept.
  A pixel can come out partly drawn. The high bytes of the colour and mask
  are ignored. Measured for the destination function; the source function is
  assumed to work the same way **[A]**.

Compare colours are in `CLR_CMP_CLR_SRC` 0x15C4 and `CLR_CMP_CLR_DST` 0x15C8.
The mask at 0x15CC is called `CLR_CMP_MSK` in the guide **[P]** (CLR_CMP_MASK
in r128_reg.h). It applies to both tests and resets to 0xFFFFFFFF. All three
keep 32 bits **[H]**.

Functions 4 and 5 have the same polarity as on the mach64, where 4 means
"destination ≠ compare colour" and a true compare keeps the destination.

Driver use **[D]**:

- The Mac OS 9 accelerator uses CLR_CMP_CNTL = **0x0100_0005** for
  transparent blits: draw source pixels that differ from the key. The key is
  the port's background colour. The card's rules give the same result as the
  emulation's older ones for this value **[H]**.
- Its text highlight uses the destination function alone (0x0000_0500 and
  0x0000_0400), with the compare mask selecting either the alpha byte or the
  RGB bytes. See [mac-drivers.md](mac-drivers.md).

## Rectangles and blits

An operation starts when a width/height register is written (table above).

- **Solid / pattern fill:** source unused, except by a source colour compare
  (see above).
- **Screen-to-screen blit:** DP_SRC_SOURCE = 2, colour source. Reads SRC_X/Y
  from SRC_OFFSET/PITCH.
- **Mono expansion from memory:** DP_SRC_SOURCE = 2 with SRC_DATATYPE 0 or 1.
  The mono bitmap pitch is SRC_PITCH × 8 × 8 *bits* per row **[A]**. The
  guide says the chip **can't** expand mono data that sits in the frame
  buffer, only host data **[S]**. Untested on the card (see open questions).
- **Host data:** DP_SRC_SOURCE = 3 or 4. The rectangle waits for data at
  `HOST_DATA0–7` 0x17C0–0x17DC (any of them, one stream), with
  `HOST_DATA_LAST` 0x17E0 marking the end **[M]**. How the card takes it is
  below, under "Host data" **[H]**.

### Screen-to-screen copies **[H]**

Copies were checked in all four directions at 8 and 32 bpp, with sources at
their own offsets and pitches. A copy acts pixel by pixel in the rectangle's
direction, rows outer and columns inner. It reads each source pixel from
memory as it stands at that moment. That's all an emulator needs when the
copy doesn't overlap itself, or when it runs the safe way over its own source.
Drivers always pick the safe direction.

A copy run the wrong way over its own source has **no defined result**. It
reads pixels it has already written. The engine reads ahead of its writes, by
roughly 32–35 pixels at 8 bpp, racing the pixel cache. So rows come out like a
snapshot of the source, like strict pixel order, or like neither:

- At 8 bpp the result repeats from the same start.
- At 32 bpp, vertical and diagonal copies don't even repeat.

An emulator can do anything there.

### Mono expansion from memory **[H]**

A blit with a mono source datatype (0 or 1) and DP_SRC_SOURCE = memory
expands a 1 bpp bitmap from VRAM through the source colours. The guide **[S]**
says the chip can't do this, only from host data; the card does, with
defects that make the guide's advice sound. Measured with forward blits at
8, 16 and 32 bpp:

- **Addressing:** source row *r* starts at SRC_OFFSET + *r* × SRC_PITCH
  bytes. SRC_PITCH counts bytes here (8 pixels per unit at 1 bpp) and is
  rounded down to a multiple of 16, like every pitch, so pitches 1–15 repeat
  the first row. Pixel *x* of a row is bit SRC_X + *x* counted from the row
  start.
- **Bit order:** LSB first in each byte, always. BYTE_PIX_ORDER is ignored for
  a memory source (it applies to host data).
- **Colours and ROP:** as for host data. Datatype 0 draws clear bits in
  DP_SRC_BKGD_CLR, datatype 1 leaves them alone, and the colour goes through
  the ROP as S. A ROP without S is a plain fill.

The defects, none of them emulated:

- **The first block of a row.** If a row continues past its first aligned
  16-byte destination block, and SRC_X is 0 or the row doesn't start on a
  16-byte boundary, that block gets only its last byte. That byte has the
  right value. The rest of the block is left alone; later blocks are right.
  At 8 bpp the last two bytes survive when only one of the two conditions
  holds, and one when both do (three samples). SRC_X from 1 to 128 on an
  aligned row, and rows that fit in one block, come out right.
- **The source scissor.** A source scissor that clips the row garbles it:
  every block before the last one inside the clip gets only its first byte
  or two, and that last block is partly wrong. A scissor that clips nothing
  only shows the first-block defect.
- **Right to left** scrambles the row, as it does for host data.

**At 24 bpp every destination byte takes a source bit of its own** **[H]**:
the bits run in order from bit 3 × SRC_X of the row, one per byte, and on
past the row's end into the next row's bits, and each byte gets the same
byte of DP_SRC_FRGD_CLR or DP_SRC_BKGD_CLR (or is left alone, for datatype
1). The ROP works per byte too. So a 24 bpp pixel can mix foreground and
background bytes, and a source row needs 3 bits a pixel. Measured left to
right with SRC_X 5 and 16-byte-aligned destination rows (where the defects
above don't show).

### Host data **[H]**

All of this was measured with direct register writes on the real card: 8, 15,
16, 24 and 32 bpp, colour and mono, about 100 cases over three runs, each one
also replayed in MAME and compared.

**One stream per rectangle.** Every HOST_DATAn register feeds the same
stream, in any mix. Rows are not padded: a row may end in the middle of a
dword and the next row carries on from there. Data sent after the rectangle
is complete is dropped.

**Colour** data is packed little-endian pixels: four per dword at 8 bpp, two
at 15/16 bpp, one at 32 bpp, and at 24 bpp a byte stream of three bytes per
pixel. DP_SRC_SOURCE 4 (byte-aligned) changes nothing for colour data.

**Mono** data is a stream of bytes in memory order. Each dword is taken as its
4 bytes, low address first, and bits within a byte follow BYTE_PIX_ORDER (MSB
first unless it's set). With DP_SRC_SOURCE 3 the bits run on across rows; with
4 each row starts on a fresh byte. SRC_DATATYPE 0 draws clear bits in
DP_SRC_BKGD_CLR, 1 leaves them alone. Set bits draw DP_SRC_FRGD_CLR. The ROP
sees the expanded colour as S.

**HOST_BIG_ENDIAN_EN** (DP_DATATYPE bit 29) swaps colour data within each
pixel: the two bytes of each 16 bpp pixel, all four bytes of a 32 bpp pixel,
nothing at 8 bpp. It never affects mono data. A GMC write leaves the bit
alone. This is what the Mac OS 9 accelerator relies on: it copies big-endian
pixels into its command buffers unswapped, sets the bit at 16 and 32 bpp, and
sends the same unswapped glyph and icon bitmaps at every depth **[D]**. At
24 bpp it does nothing **[H]**. Mono host data at 24 bpp expands per pixel
as at the other depths (MSB and LSB first, FG/BG and leave-alone) **[H]**.

**Scissor, ROP, write mask:** as for any other source. Clipped pixels still
use up their data.

**Direction:** bottom to top works, with DST_Y_X as the bottom row. **Right to
left is broken.** The engine writes aligned 16-byte blocks from right to
left, but fills each block left to right. The first slot of every block gets
a value that isn't in the data, and the rows drift out of step. Drivers
always send host data left to right, so an emulator can do anything there.

**The 8-dword buffer and HOST_DATA_LAST.** The engine keeps host data in an
8-dword buffer. Each transfer fills it from slot 0, and it keeps its contents
between transfers. **HOST_DATA_LAST does not cut a short transfer off.** The
engine finishes the rectangle by going round the buffer again. So with 8 or
more dwords sent, the last 8 repeat until the rectangle is full. With fewer,
the slots this transfer didn't write still hold an earlier transfer's data,
which comes round too. Leftovers are stored in the form the earlier transfer
left them. The bit order seems to be applied as data goes in: colour dwords
replayed in an MSB-first mono transfer came out with each byte's bits
reversed, and in an LSB-first one they didn't.

**Without HOST_DATA_LAST** (none of this happens when a driver sends exactly
the data the rectangle needs, or ends with HOST_DATA_LAST):

- The engine draws in whole 4-dword units, for colour and mono alike. Data
  that ends partway through a unit leaves the engine busy, waiting for the
  rest, even when the rectangle already has every pixel it needs. 4, 12, 16,
  48, 52 and 104 dwords completed; 5, 6, 9, 21, 39 and 65 hung, each sent
  exactly as the rectangle needed.
- **Mono** data only starts drawing once 8 dwords (a full buffer) or all of
  the rectangle's data are in: 6 of 12 drew nothing (three times), 9 of 9
  drew 8. **Colour** data doesn't wait: 6 of 20 drew the first 4 dwords'
  pixels, 6 of 6 drew 4.
- While it waits, its FIFO is empty but GUI_STAT stays busy, and a pixel
  cache flush never finishes. **A VRAM access then hangs the PCI bus.** A GUI
  soft reset (without the usual flush first) clears it. If the engine had
  stopped partway through a row, the reset loses the aligned 16 bytes of VRAM
  holding the last pixel drawn, apparently a pixel cache line not yet written
  back. Stopped at the end of a row, it loses nothing.
- GUI_STAT reads 0xAC00_0040 while the engine waits, 0xAD00_0040 while a
  mono transfer hasn't started drawing yet.

The emulation models all of this (the units, the start rule, the buffer's
stored form, GUI_STAT busy and the soft reset's loss) for rectangles started
through the registers. A CCE HOSTDATA_BLT packet doesn't report busy: packets
run to completion, and how the microcode ends a short one isn't known.

### 24 bpp differences **[H]**

Measured with pcipoke (rage128_2d_24bpp.py, run 20261214-135237): the same as
the other depths for fills, ROPs, the write mask, blits (all four directions,
overlaps, separate source pitch), lines and line patterns, colour host data
and mono host data; different in four places, all of which look like an
8 bpp engine with three bytes a pixel:

- colour compare per byte (see Colour compare);
- mono expansion from memory one bit per byte (see above);
- colour brushes at 4 bytes a brush pixel, and brush columns from the
  rectangle's left edge rounded down to 8 (see Brushes);
- tiled surfaces follow the layout in [pci-and-apertures.md](pci-and-apertures.md)
  with the pitch register in 8-byte units, pixels straddling tile columns
  byte by byte.

HOST_BIG_ENDIAN_EN does nothing at 24 bpp.

## Bresenham lines

| Register | Notes |
|----------|-------|
| `DST_BRES_ERR` 0x1628, `DST_BRES_INC` 0x162C, `DST_BRES_DEC` 0x1630 | 20-bit signed: bits 19:0 read back **[H]** |
| `DST_BRES_LNTH` 0x1634 | Length in pixels, bits 13:0 **[H]**. Writing it draws the line |
| `DST_BRES_LNTH_SUB` 0x1638 | Length in 1/16 pixel, bits 17:0 (14.4). Writing it loads DST_BRES_LNTH with the whole part and draws the line **[H]** |
| `DP_CNTL_XDIR_YDIR_YMAJOR` 0x16D0 | X direction in bit 31, Y direction in bit 15, Y major in bit 2 **[S]/[8]** (the address is from 86Box). A view of DP_CNTL bits 0–2 in both directions; only those three bits read back **[H]** |

The line starts at DST_X/Y, with direction and major axis from DP_CNTL.

ATI's PIO line code **[S]** writes DST_Y_X, then DP_CNTL_XDIR_YDIR_YMAJOR, then
ERR = −major, INC = 2·minor, DEC = −2·major, and last LNTH = major + 1, so the
length counts both end points. It draws patterned lines the same way with a
line brush and ROP PATCOPY. ATI's engine set-up clears ERR, INC and DEC.

### The walk **[H]**

Measured with direct register writes in the pcipoke rig, and checked against
the emulation by replaying the recorded accesses in MAME.

- **Each pixel:** plot, step the major axis, add INC. If the error is now
  positive, or zero (see below), step the minor axis and add DEC. With
  ATI's set-up this draws the textbook line: all eight octants, at 8, 15, 16
  and 32 bpp.
- **A zero error** steps the minor axis, except with DP_CNTL BRES_SIGN set on
  X-major lines going down and Y-major lines going right. With BRES_SIGN set
  a line and its reverse cover the same pixels; with it clear they differ
  wherever the error hits zero. The manual's two cases in which a zero error
  "counts as positive" (X-major with DST_Y_DIR 0, Y-major with DST_X_DIR 0)
  are the octants that keep stepping.
- **Length:** LNTH pixels. LNTH 0x2000–0x3FFF draws nothing and leaves DST_X
  and DST_Y alone, as if bit 13 were a sign.
- **Afterwards** DST_X/DST_Y are one step past the last pixel, minor step
  included. DST_BRES_ERR holds the error then **plus INC**: the card adds INC
  once before the first pixel and tests the sum, so the register runs one
  INC ahead. INC and DEC are unchanged.
- **DST_LAST_PEL** draws one more pixel at that end position. DST doesn't
  move any further. LNTH 0 with DST_LAST_PEL draws a single pixel.
- **The pixel** goes through the scissors, colour compare, ROP3 and write
  mask as for fills. A ROP that uses S reads the memory source pixel at
  SRC_X/SRC_Y (DP_SRC_SOURCE = memory), the same pixel for the whole line.

Values ATI's set-up never writes behave in ways no simple rule above
reproduces, and no driver is known to write them, so the emulation doesn't
model them:
- a positive starting ERR moves the first pixel along the minor axis;
- a positive DEC keeps stepping the minor axis until the 20-bit error wraps,
  so the line runs off;
- ERR = INC = DEC = 0 never steps the minor axis.

### Line patterns **[H]**

Lines read **every** brush along the line, never by screen position:

- **Column:** a pointer that starts at BRUSH_Y_X bits 20:16 and counts one per
  pixel. 8-pixel brushes (0–3, 10, 11) take it mod 8, 32-pixel brushes (6–9)
  mod 32. The DST_LAST_PEL pixel takes position LNTH.
- **Row:** BRUSH_Y (bits 12:8) alone. A 1×8 brush (4, 5, 12) therefore draws
  one constant bit or colour along a line.
- Bit order and the data layout are as for rectangles, and the solid brush
  is the foreground colour.
- BRUSH_SCALE has no effect.
- **After a line,** bits 20:16 are reloaded from BRUSH_X (bits 4:0). With
  DP_CNTL POLY_LINE set, codes 0–3 keep the running pointer mod 8 and codes
  6–9 mod 32, the DST_LAST_PEL pixel included, so the next line's pattern
  carries on. Codes 4, 10, 11, 12 and 13 leave bits 20:16 at 0 (5 not
  checked).
- A plain GMC write sets POLY_LINE (see DP_CNTL), so a driver wanting each
  line's pattern to start afresh clears it with a DP_CNTL write.

86Box **[8]** reads only codes 2/3, 6/7 and 11 along lines and draws the
others solid, tests the error before adding INC (so ATI's set-up ends one
minor step short), and leaves DST_X/DST_Y and DST_BRES_ERR unchanged.

## Trapezoids

The 2D engine inherited the mach64's trapezoid walker. No shipped driver is
known to use it, and neither the emulation nor 86Box implements it.

| Register | Notes |
|----------|-------|
| `LEAD_BRES_ERR` 0x1600, `LEAD_BRES_INC` 0x1604, `LEAD_BRES_DEC` 0x1608 | Leading edge Bresenham terms **[D]**. Write-only views of DST_BRES_ERR/INC/DEC: they read 0 and a write shows up in DST_BRES_* (20 bits) **[H]**. Writing DST_BRES_* instead draws the same **[H]** |
| `TRAIL_BRES_ERR` 0x160C, `TRAIL_BRES_INC` 0x1610, `TRAIL_BRES_DEC` 0x1614 | Trailing edge Bresenham terms, 20 bits signed, read back **[H]** |
| `TRAIL_X` 0x1618, `TRAIL_X_SUB` 0x1620 | Trailing edge X: one 14.4 register. TRAIL_X_SUB keeps 18 bits; TRAIL_X reads its top 14; a TRAIL_X write sets the fraction to 8 (½) **[H]** |
| `LEAD_BRES_LNTH` 0x161C, `LEAD_BRES_LNTH_SUB` 0x1624 | Height (the _SUB form in 1/16 row). Writing either draws the trapezoid; both read 0, and DST_BRES_LNTH reads the number of rows drawn **[H]** |
| `DST_X_SUB` 0x15A4, `DST_Y_SUB` 0x15A8 | DST_X and DST_Y as 14.4: 18 bits kept, the plain registers read the top 14, and DST_X/DST_Y/DST_Y_X writes set the fraction to 8 **[H]** (as XFree86's comment says) |
| 0x1780–0x1794 | `BRES_DST_ERR_DEC`, `TRAIL_BRES_T12_ERR_DEC`, `TRAIL_BRES_T12_INC`, `DP_T12_CNTL`, `DST_BRES_T1_LNTH`, `DST_BRES_T2_LNTH` (Linux aty128.h) **[D]**. All read 0. A BRES_DST_ERR_DEC write loads DST_BRES_DEC with its low 20 bits and leaves DST_BRES_ERR alone; the next three change no register read here; the two LNTH registers weren't written **[H]**. Probably a triangle as two trapezoids (T1, T2) |

The addresses are from xf86-video-r128's r128_reg.h and Linux's aty128.h;
the same names are in ATI's own register name table in its Windows OpenGL
driver (without the T12 set). The DP_CNTL bits are 0 (leading edge X
direction), 1 (Y direction), 6 (trailing edge X direction), 7 (fill
direction) and 8 (BRES_SIGN) **[D]**.

The only programming example is XFree86's R128SubsequentSolidFillTrap
(r128_accel.c), which is compiled out ("Trapezoids don't work"; the notes at
the top of the file say it might, with the right Bresenham error values). It
writes DP_CNTL (bit 0 if the left edge goes right, bit 6 if the right edge
does, bits 1 and 7 always, BRES_SIGN commented out), DST_Y_SUB and DST_X_SUB
(the left edge), TRAIL_BRES_ERR = e − dx, INC = dx, DEC = −dy and TRAIL_X_SUB
for the right edge, the same for the left edge in LEAD_BRES_*, and last
LEAD_BRES_LNTH_SUB = height << 4. A disabled variant swaps the roles (lead on
the right, bit 7 clear). Its comment says the non-_SUB position registers set
the sub-pixel part to 0.5 (0x08). Its error terms are in whole pixels while
the positions are in 1/16, which may be why it failed. The mach64 3D HAL
scales its terms by 4 for quarter-pixel vertices.

PM4_VC_FPU_SETUP has a TRAP_BITS_DISABLE bit (9) next to FPU_SUB_PIX_2BITS/
4BITS **[D]** (r128_reg.h). So the setup engine probably draws triangles
through this walker, and its fill rule and sub-pixel handling are the 3D
rasteriser's too. That is where the walker matters for emulation; it's to be
probed with the 3D engine.

**No driver uses it** **[D]**. None of these writes the registers above
(checked by disassembly; the only access is the ROM ndrv zeroing DST_X_SUB
and DST_Y_SUB in its engine set-up):

- XFree86 r128 (compiled out, see above);
- ATI's NT4 driver 4.3.3261 (display driver, OpenGL, miniport): fills go
  through POLYSCANLINES;
- ATI's XP driver 6.13.10.5004 (the same): its GradientFill takes only the
  two rectangle modes, triangles go back to GDI;
- Mac OS 9: the card ROM ndrv, ATI Graphics Accelerator 5.6.5 and the RAVE
  engine;
- Mac OS X 10.4: the ATIRage128 kext, GA plugin and GL bundle 1.4.4;
- 86Box's Windows 9x/2000 and Linux driver traces never needed them.

### What the card does **[H]**

Measured with pcipoke's `rage128_2d_trap.py` (run 20261215-091255: register
readback and 18 small trapezoids at 32 bpp, solid brush, PATCOPY). The rules
below reproduce every image and every register read afterwards except the
one noted. Sub-pixel starts were only tried with error terms of 0, and
BRES_SIGN only on right-going edges.

- **Start:** writing LEAD_BRES_LNTH or LEAD_BRES_LNTH_SUB draws; the other
  registers draw nothing. The lead edge starts at DST_X_SUB, the trail edge
  at TRAIL_X_SUB, both as pixel (X_SUB − 8) >> 4, i.e. floor(x − ½).
  Before the first row each edge steps (by one pixel in its DP_CNTL
  direction, adding DEC, not INC) while its error is ≥ 0, or > 0 with
  BRES_SIGN. So ERR = 0 with the integer registers (x + ½) starts one pixel
  further on.
- **Rows:** going down (DP_CNTL bit 1), the rows whose centre (row + ½) lies
  in [y, y + h), y = DST_Y_SUB and h the height in 1/16; going up, those in
  [y − h, y). The integer registers give y + ½ and a whole height, so
  DST_Y_X y and LEAD_BRES_LNTH n draw rows y to y + n − 1 going down, and
  y − n to y − 1 going up.
- **Each row:** the span from the lead edge to the trail edge, **both edge
  pixels included**: [lead, trail] with bit 7 set (fill left to right),
  [trail, lead] with it clear; nothing if the edges are the wrong way round
  for the fill direction, one pixel if they are equal. Then each edge adds
  INC and steps while its error is ≥ 0 (> 0 with BRES_SIGN), adding DEC. A
  shallow edge so moves several pixels between rows; the span only covers
  where it is on each row.
- **BRES_SIGN** (bit 8) applies to both edges: with it set a zero error
  doesn't step.
- **Scale:** only the ratios of ERR, INC and DEC matter. The same edge with
  all three ×16 draws the same.
- **Afterwards** DST_X/TRAIL_X are the edges after the last row's step (the
  _SUB forms with fraction 8), DST_Y the row after the last, DST_BRES_ERR
  and TRAIL_BRES_ERR the errors, DST_BRES_LNTH the row count. A second
  trapezoid that writes only DP_CNTL, the trail terms, TRAIL_X and the
  height carries on from there and draws as expected (a triangle in two
  halves). In that one case the registers read afterwards were those of its
  last row (DST_Y 27, not 28, and the edges and error one step back), which
  the rules above don't explain.
- **GUI_STAT** read straight after the start write: 0xBD000040, sometimes
  with bit 23 (EDGEWALK) set too.

Unlike the mach64's walker as 86Box models it, both edge pixels are drawn,
and equal edges draw one pixel.

Pictures of every case (made with pcipoke's `tools/r128_trap_png.py`), for
example the vertical-edge reference, the 45° tie with and without BRES_SIGN,
and the two-trapezoid triangle:

![rect-int](img/trapezoids/rect-int.png)
![diag](img/trapezoids/diag.png)
![diag-sign](img/trapezoids/diag-sign.png)
![two](img/trapezoids/two.png)

All 18 are in [img/trapezoids/](img/trapezoids/), with a contact sheet.

Not measured: sub-pixel starts with non-zero error terms, BRES_SIGN on
left-going edges, ROPs, brushes, write mask, colour compare, scissors and
other depths, and drawing through the 0x1780–0x1794 set.

## Scaler registers

A scaled copy from a texture-format source into the 2D destination. It starts
when `SCALE_DST_HEIGHT_WIDTH` is written.

The CCE's SCALING packets are the same thing: the microcode writes their 11 dwords to
0x1CA0, 0x1C9C, 0x1A08, 0x1A20, 0x1998, 0x199C, 0x19D8, 0x19A0, 0x19A4, 0x19B0 and
0x19B4 **[D]**. It never writes 0x1994, 0x19A8 or 0x19AC.

**Mac OS X draws its 32-bit ARGB cursor with these registers** **[D]**: blended, with
MISC_3D_STATE_CNTL_REG = 0x0054_0100 (source alpha / inverse source alpha),
and clipped to the cursor rectangle with SC_TOP_LEFT_C / SC_BOTTOM_RIGHT_C.

Measured with pcipoke `rage128_2d_scaler.py`, runs 20261228-081447, -082859 and -083616. The rules below
give every pixel of them, but for error diffusion **[H]**.

| Register                                 | Bits that read back | Notes                                                                                                                                                                                                               |
|------------------------------------------|---------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `SCALE_SRC_HEIGHT_WIDTH` 0x1994          | 0x07FF_0FFF         | Where the source ends: height in 26:16, width in 11:0. 0: no end                                                                                                                                                    |
| `SCALE_OFFSET_0` 0x1998                  | 0x03FF_FFFF         | PRIM_TEX_0_OFFSET_C without its tile bits, which writing this clears. Any texel's address                                                                                                                           |
| `SCALE_PITCH` 0x199C                     | 0xC01F_01FF         | 8:0 in units of 8 texels. 20:17 pick another offset register: 1 PRIM_TEX_1_OFFSET_C, 11 SEC_TEX_0. 31:30 multiply it by 2 (1) or 4 (2), and 3 does nothing, but 0x19D8 overwrites them                              |
| `SCALE_X_INC` 0x19A0, `_Y_INC` 0x19A4    | all                 | Signed 16.16, low bits included                                                                                                                                                                                     |
| `SCALE_HACC` 0x19A8, `SCALE_VACC` 0x19AC | 0x0FFF_FFFF         | Where the walk starts, 12.16                                                                                                                                                                                        |
| `SCALE_DST_X_Y` 0x19B0                   | none                | X in 31:16, Y in 15:0. Sets DST_X and DST_Y                                                                                                                                                                         |
| `SCALE_DST_HEIGHT_WIDTH` 0x19B4          | none                | Trigger. A width or height of 0 draws nothing                                                                                                                                                                       |
| 0x19D8 (no known name)                   | 0x3000_0000         | Writes both accumulators, in half texels: X in 12:0, Y in 27:16. 31:30 go to SCALE_PITCH, 29:28 to TEX_CNTL bits 22 and 5. Bit 28 hangs the engine                                                                  |
| `PRIM_TEXTURE_COMBINE_CNTL_C` as 0x1A08  | 0x0E3F_FCFF         | The same register as 0x1CB4. Function 0 passes the texel on                                                                                                                                                         |
| `SCALE_3D_DATATYPE` 0x1A20               | 0xC3FF_03FF         | Source datatype (texture format codes) in 3:0, the palette's format in 9:8 (0 RGB565, 1 ARGB1555, 2 ARGB4444). 9:0 are PRIM_TEX_CNTL_C 25:16, and 25:16 are SEC_TEX_CNTL_C 25:16. 31:30 are probably CLR_CMP_FCN_3D |

**It's the 3D engine's texture unit walking a rectangle.** Texel formats, filter weights,
blending, the alpha test, the 3D colour key, the alpha mask and dithering work as in
[3d-engine.md](3d-engine.md), with the same bits:

- MISC_3D_STATE_CNTL_REG SCALE_3D_FN has to be 1. Bit 10 switches the filter off.
- **Alpha is 0xFF** unless SCALE_3D_CNTL bit 30 is set.
- **Blending needs TEX_CNTL_C bit 9.** So the cursor's alpha only works with both bits set.
  Mac OS X sets SCALE_3D_CNTL to 0xC000_0002, and writes the enable bit to **TEX_CNTL (0x1800)**: 0x300,
  after a TEX_CNTL_C of 0x0080_0000, which only flushes **[D]**. 0x1800 is TEX_CNTL_C by another address, and
  what's written last to either counts (`r128_scaler_cursor` and `r128_scaler_regs`, runs 20261228-094320 and
  -094326) **[H]**. An emulation that ignores it draws a black 32×32 box around the beachball.

**The walk**

- Pixel *i* shows texel `(HACC + i·X_INC) >> 16`, and rows likewise, in 28 bits (27 for rows). The last write
  to 0x19D8 or the accumulators counts.
- The position is unsigned and stops at the last texel. Left of or above the source it's a large
  number, so that shows the last texel too, not the first.
- It goes on under scissors and left of and above the surface.
- A second rectangle starts from the same texel again, unless the accumulators are written.
- Bottom to top works. **Right to left hangs the engine.**

**The filter** has the textures' formula and 4-bit weights. It also **depends on the wrap mode for T that
3D drawing left behind**: with PRIM_TEX_CNTL_C bits 12:11 = 3 (border), wherever the vertical fraction is a half
or more, the upper row's texels are PRIM_TEXTURE_BORDER_COLOR_C. That's so in the whole picture, not
only at its edge, and the border colour's own alpha counts. SCALING packets don't write those registers, and are
affected in the same way. The other wrap modes, the wrap mode for S and the filter fields there do nothing, nor do
TEX_SIZE_PITCH_C and CONSTANT_COLOR_C.

**Tiled sources** only work through the 3D engine's registers: PRIM_TEX_0_OFFSET_C bit 31, written after
SCALE_OFFSET_0, gives the 2D engine's tile layout. So SCALING packets can't have them, whatever the guide says.

**4:2:2 sources:** the filter blends luma, U and V, each texel with its own pair's chroma. The
conversion to RGB comes last.

**Destinations**

- 565, 1555, 4444 and 332 as in 3D: cut, or with ROUND_EN half a step added first (not for alpha,
  not for 4444), or dithered.
- 8 bpp (datatype 2) gets the red channel.
- 24 bpp works, but scissors count bytes there.

**The 2D state:** ROPs, brushes, scissors, the write mask and the destination compare work as for
blits. The source scissor does nothing. **The source compare can look at the wrong pixel:** if the
rectangle starts at an odd pixel, pixel X is drawn or not by the colour of pixel X ^ 1. At an even
one it's right, whatever the depth or the scale. The first column's other pixel is left of the
rectangle; the end of the row before stands in for it, as in packets. With the filter on, what the first column goes by isn't known.
The 3D key and the alpha mask are always right.

With SCALE_3D_FN 0 the trigger starts an ordinary blit, with 2 or 3 it draws a gradient (next section).

## Gradient rectangles

With SCALE_3D_FN 2 (or 3, which does the same) the source of a 2D rectangle isn't memory but the 3D engine's
interpolators. ATI's Windows XP driver draws GDI's GradientFill this way, and Mac OS X's OpenGL writes the
registers for the four channels **[D]**. Measured with pcipoke `rage128_2d_gradient.py`, runs 20261228-095202 and
-095501; the rules below give every pixel **[H]**.

| Interpolator   | Step across | Step down | Start  | Used              |
|----------------|-------------|-----------|--------|-------------------|
| Red            | 0x1A40      | 0x1A44    | 0x1A48 | always            |
| Green          | 0x1A4C      | 0x1A50    | 0x1A54 | always            |
| Blue           | 0x1A58      | 0x1A5C    | 0x1A60 | always            |
| Specular red   | 0x1A64      | 0x1A68    | 0x1A6C | TEX_CNTL_C bit 11 |
| Specular green | 0x1A70      | 0x1A74    | 0x1A78 | TEX_CNTL_C bit 11 |
| Specular blue  | 0x1A7C      | 0x1A80    | 0x1A84 | TEX_CNTL_C bit 11 |
| Alpha          | 0x1A88      | 0x1A8C    | 0x1A90 | always            |
| Fog factor     | 0x1A94      | 0x1A98    | 0x1A9C | TEX_CNTL_C bit 7  |

Steps read back 0x1FFF_FFF0, starts 0x01FF_FFF0. **While SCALE_3D_FN is 0 writes to them are ignored.**

- **What starts it:** SCALE_DST_HEIGHT_WIDTH, DST_HEIGHT_WIDTH or DST_WIDTH_HEIGHT, if the ROP takes the source and
  the source is memory. A DP_GUI_MASTER_CNTL without bit 27 clears SCALE_3D_FN, and it's an ordinary blit again.
- **A pixel:** start + column × step across + row × step down, in 16.16 without the 4 lowest bits. The whole part
  counts modulo 512: 0-255 as it is, 256-383 gives 255, 384-511 gives 0.
- **The starts move on** by the rectangle's rows, so the next one continues below it unless they're written again.
- **After that** come specular colour, fog, the alpha test, blending, rounding or dithering, the ROP and the write mask,
  as in 3D. The combiner and SETUP_CNTL's colour function do nothing. 8 bpp gets red.
- **The source compare** has the scaler's fault: in a rectangle that starts at an odd pixel, pixel X goes by X ^ 1. For the
  first column that's left of the rectangle, and the pixel on its right stands in.
- **Clipping** doesn't move the gradient.
- **Right to left** works, with the steps across going left. **Bottom to top** starts two steps down too far, less 0x20.
- **SETUP_CNTL bit 0** set makes DP_CNTL's direction bits read as 0, so it's drawn right to left and bottom to top. After
  it's cleared, DP_CNTL has to be written again.
- **With a texture (TEX_CNTL_C bit 4) the engine hangs.**

The XP driver writes SCALE_3D_CNTL 0x82 (SCALE_3D_FN 2, dithering by the table), a DP_GUI_MASTER_CNTL with bit 27 and ROP 0xCC,
and the nine registers from 0x1A40 in one go. It leaves alpha as it is.

## Timing **[H]**

Measured with pcipoke `rage128_2d_time.py`, run 20261228-101414, on the card and at the clocks of "Timing" in
[3d-engine.md](3d-engine.md): the engine at 90 MHz, 128-bit memory at 100. Engine clocks for one of many in a packet:

| Size  | Fill, 32 bpp | Fill, 8 bpp | Copy, 32 bpp | Copy, 8 bpp |
|-------|--------------|-------------|--------------|-------------|
| 1x1   | 11           | 11          | 30           | 24          |
| 8x8   | 32           | 16          | 93           | 81          |
| 16x16 | 106          | 41          | 250          | 148         |
| 32x32 | 363          | 170         | 763          | 422         |
| 64x64 | 1204         | 525         | 2498         | 1047        |
| 64x8  | 138          | 49          | 363          | 144         |
| 128x1 | 41           | 16          | 118          | 47          |
| 8x64  | 311          | 300         | 623          | 548         |
| 1x64  | 276          | 290         | 623          | 558         |

**By rule**, within 20% for most:

- a fill: bytes / 16, and 3 a row for up to 64 rows, and at least 11. Mono characters by SMALL_TEXT or HOSTDATA_BLT take
  as long, or a little less.
- a copy: bytes / 7.5, 7 a row for up to 64 rows, and 20 to start.

| 640x480                                                  | MB/s | Clocks a byte |
|----------------------------------------------------------|------|---------------|
| Fill                                                     | 1440 | 1/16          |
| Fill, tiled                                              | 1062 | 1/12          |
| Fill with a ROP that reads the destination (invert, XOR) | 585  | 1/6.5         |
| Copy                                                     | 676  | 1/7.5         |
| Copy from tiled to linear                                | 590  | 1/6.6         |
| Copy from linear to tiled                                | 558  | 1/6.2         |
| Copy from tiled to tiled                                 | 432  | 1/4.8         |
| Copy with XOR                                            | 402  | 1/4.5         |

- **Pixels hidden by the scissor take as long as shown ones** (three quarters as long for a copy). A fill that is hidden
  completely takes its full time.
- Free: mono patterns, the write mask, the colour compare, a solid brush with a copy. Colour patterns cost 22% at 32 bpp,
  nothing at 8.
- Source and destination out of step, right to left and bottom to top: 5 to 10% slower.
- **Lines** (POLYLINE): 16 clocks and 2 a pixel if level, else about 12 and 3.3 a pixel, whatever the depth, dashed or not.
- **The scaler and gradients:** half a clock a pixel. Blending at 32 bpp takes 0.93, halving the size 1.0 for each pixel
  drawn.
- **Between rectangles:** PC_GUI_CTLSTAT costs 70 to 85 clocks after a small fill and 25 to 35 after a small copy, a flush
  (3) a little less than a purge (0x100). FLUSH_7 costs 10 to 40. A 16x16 window copy as Mac OS X sends it, with its flush, wait
  and fence, takes 344 clocks (3.8 us) instead of 250.

## Bus-master GUI DMA

Mac OS X copies surfaces from VRAM to system memory with it **[D]**. A table of 16-byte little-endian descriptors says what
to copy. The address of the table goes to **0x0A50**:

| Bits | Contents |
|------|----------|
| 31:4 | The table's bus address, 16-byte aligned |
| 0    | 1 = VRAM to memory, 0 = memory to VRAM **[H]** |

| Dword | Contents                                |
|-------|-----------------------------------------|
| 0     | Frame buffer offset                     |
| 1     | System memory (bus) address             |
| 2     | Command, below                          |
| 3     | Unused: nothing is written back **[H]** |

| Command bits  | Meaning                                                                   |
|---------------|---------------------------------------------------------------------------|
| 20:0          | Byte count, 2 MiB − 1 at most **[H]** (the guide has 11:0, 4 KiB **[S]**) |
| 21–26, 27, 29 | No effect seen **[H]**. Mac OS X sets 27 and 29 **[D]**                   |
| 28            | **Froze the rig's PCI bus** **[H]**                                       |
| 30            | The frame buffer offset stays: the same 16 bytes over and over **[H][S]** |
| 31            | End of the list                                                           |

On the card **[H]** (pcipoke `rage128_bm.py`):

- **Neither address goes through the GART**, whatever BM_CHUNK_0_VAL has.
- Both addresses and the count can be anything, not only multiples of 4.
- **BM_QUEUE_STATUS** 0x0A10 reads 0x0080_2222 when idle and 0x0880_1222 meanwhile: bit 27 is busy, and one of bits
  15:12's two free places in the queue is taken. BM_QUEUE_FREE_STATUS 0x0A14 reads the same as 0x0A10 when idle.
- The end of the list sets GEN_INT_STATUS bit 16, BUSMASTER_EOL.
- **WAIT_UNTIL bit 7** waits for it, the manual's BM_VIP3_IDLE, and bit 9, BM_GUI_IDLE, doesn't. So 0x0A50 is probably VIP
  channel 3, and Mac OS X borrows it.
- **Speed:** 60 MB/s to memory and 76 MB/s to VRAM (33 MHz PCI, Intel 810). A list of 4 KiB pieces costs 3% more than one of
  1 MiB.

The Pro guide **[P]** also has `BM_ABORT` at 0x0A88. The guide **[S]** starts a copy to VRAM with BM_SYSTEM_TABLE and a
SYSTEM_TRIGGER code of 0 in the address, which fits bit 0 above.
