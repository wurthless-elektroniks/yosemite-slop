# Open questions, contradictions, and tests for real hardware

What we know we don't know. Each item says what the sources say and what would
settle it. A measurement on the card settles a question even against ATI's
documentation. Many of these can now be settled with a real Apple OEM Rage 128 GL
in an x86 test rig (pcipoke); the ones it has settled are at the end.

## Contradictions between sources

Numbers are kept from earlier versions so references stay valid; settled items
have moved to the end.

### 2. OFFSET_FLIP_CNTL polarity

- **Manual [M]:** CRTC_OFFSET_CNTL bit 16 = 0 flips at vblank, 1 flips at any
  hblank.
- **Emulation [A]:** bit set waits for vblank, clear is immediate.

**Test:** write CRTC_OFFSET mid-frame with the bit clear, then set. Watch
GUI_TRIG_OFFSET (CRTC_OFFSET bit 30, "flip pending") and the picture.

### 4. BRUSH_Y_X layout for the 3D stipple

- **Real card [H]:** 2D patterns take X from bits 4:0 and Y from bits 12:8,
  and ignore bits 20:16 (see [2d-engine.md](2d-engine.md)).
- **Driver [D]:** Mac OS 9's RAVE engine writes the polygon stipple origin
  with Y in bits 20:16, and the emulation reads it there for 3D.

- **Guide [S]:** bits 20:16 are the starting BRUSH_X pointer for *lines*,
  reloaded at the end of each line (from BRUSH_X, or from the running pointer
  with POLY_LINE set). It says nothing about the 3D stipple.

Either the 3D stipple reads the origin differently from 2D, or Mac OS 9's Y
offset has no effect on hardware. The guide's reading suggests the second.
Probe 1e settled the 2D side **[H]**: on lines 20:16 is the pattern pointer,
as the guide says (see [2d-engine.md](2d-engine.md)), and lines take the
row from BRUSH_Y in 12:8. The 3D stipple is still open. **Test:** a stippled triangle with a
nonzero Y origin in bits 20:16, then in bits 12:8, read back. The stipple bit
order (see [3d-engine.md](3d-engine.md)) can be checked in the same run. In
2D, the bit order applies per byte for the 32-pixel brushes.

### 5. PLL VCO range

- The manual gives 125–250 MHz.
- ATI's NT miniport falls back to 118–236 MHz with a 29.5 MHz reference.

The reference itself is settled (29.498 MHz on the Apple card, see below).

### 6. CONFIG_CNTL revision field width

- The manual gives CFG_ATI_REV_ID as 19:16.
- The emulation returns 20:16.

The Apple card reports PCI revision 0. ATI's Win9x driver only knows GL/VR
revisions 2 and 3.

### 8. Conflicting notes on Mac OS 9's SETUP_CNTL

One emulation comment says Mac OS 9 writes SETUP_CNTL = 0. Another says it
sets TEXTURE_ST_DIRECT (bit 9). Re-check the RAVE engine's context emit
before relying on either.

### 10. Z_PITCH_C bit 0

- **86Box [8]:** bit 0 of the pitch is ignored.
- **Real card [H]:** Mac OS X's Chess draws cleanly with Z_PITCH_C = 0x2F,
  which only works if the pitch is 47 × 8. Settled in favour of using bit 0.

How many bits the field has isn't known. The emulation takes 10, like the
DST_PITCH_OFFSET pitch field.

### 12. DAC_CNTL bit 7 and analog monitor sense

The Mac Open Firmware driver sets DAC_CNTL bit 3, puts a grey in OVR_CLR and
reads DAC_CNTL back. Bit 7 is probably the DAC comparator's output (as on
later ATI parts); the emulation always returns 0, so the firmware sees no
monitor there. **Test:** the same sequence on a card with and without a
monitor attached.

### 13. POLYSCANLINES (0x18) payload

- **Emulation [A]**, read from ATI's NT driver: per scanline (span count << 16
  | y), then spans.
- **Guide [S]** and **86Box [8]** (from Windows 98 driver traffic): an entry
  count, then per entry a span count, (height << 16 | y) and the spans.
- Neither says whether a span's end is drawn. 86Box excludes it, from a
  window frame drawn with nested spans.

**Test:** step 2b, sending both layouts through the CCE with the Mac
microcode. Then recheck the NT driver capture: it may fit the guide's layout
with a count of 1.

### 14. TRANS_BITBLT (0x1C) payload

- **Emulation [A]:** CLR_CMP_CNTL, the two reference colours, then any number
  of BITBLT triples.
- **Guide [S]:** the same three dwords, then **one** blit, with X in the low
  half of the positions.
- **86Box [8]:** one blit, but the Windows drivers put X in the high half, as
  BITBLT does.

**Test:** step 2b, one packet with two blits and X/Y values that tell the
packings apart.

### 15. LOAD_PALETTE (0x2C) payload

- **Emulation [A]:** the first dword is the start index.
- **Guide [S]:** the first dword is a size code (1 = 16 entries, 2 = 256), for
  2D scaling.

Mac OS 9 loads texture palettes through 0x1968/0x196C instead, so no Mac
driver output decides it. **Test:** step 2b, load a palette both ways and read
it back through a palettised scale or texture.

### 16. Scaler block dword 6

- **86Box [8]:** the source start, in half pixels (Y in 29:16, X in 13:0).
- **Guide [S]:** reserved, write 0.

**Test:** a SCALING packet with a nonzero dword 6. Mac OS 9's CNTL_SCALING
output shows what it sends there.

### 17. Which CNTL_ header fields a packet carries

- **Emulation [A]:** the source pitch/offset and source scissor dwords are
  present only for packets with a source.
- **Guide [S]** and **86Box [8]:** every packet carries the dwords its GMC
  bits 0–3 ask for.

**Test:** step 2b, a CNTL_PAINT_MULTI with GMC bits 0 and 2 set.

### 19. Alpha test encoding

- **86Box [8]** and the guide's 3D chapter **[S]:** 0 never, 1 <, 2 <=,
  3 ==, 4 >=, 5 >, 6 !=, 7 always.
- The guide's packet appendix **[S]:** 0 never, 1 <, 2 ==, 3 <=, 4 >,
  5 !=, 6 always.

The emulation uses the first table. **Test:** 3D probes, every function against a few reference values.

### 20. MIN_BLEND 4

- **86Box [8]:** nearest, blended between levels.
- **Guide [S]:** "1×1 filtering".

**Test:** 3D probes, a mipmapped texture with flat-colour levels.

### 21. Texture combiner details

- Function 13: **86Box [8]** *f*·(1 − texture α) + *x*; **guide [S]**
  *f* + *x*·texture α.
- The secondary unit's input: **86Box [8]** uses the primary unit's output
  for INPUT_FACTOR 4 and 8 alike; the **guide [S]** has 4 as the interpolated
  colour and 8 as the previous stage's (and likewise 5/9 and alpha 2/4).
- COLOR_FACTOR 0, 1 and 8: in 86Box **[8]**, reserved in the guide **[S]**.

**Test:** 3D probes, single textured triangles with known texel, vertex and
constant colours.

### 22. Z_PIX_WIDTH 2

- **86Box [8]:** 32 bits holding 24-bit Z in the upper three bytes.
- **Guide [S]:** a 32-bit Z buffer.

**Test:** 3D probes, draw with Z_PIX_WIDTH 2 and read the Z buffer back.

### 23. Table fog: power-on contents, readback, Z to index

The driver uploads the table (see "Table fog" in
[3d-engine.md](3d-engine.md)); the open part is what the chip does with it.

- ~~**Power-on contents and readback.**~~ Settled on the card (see "Table
  fog" in [3d-engine.md](3d-engine.md)): the table reads back through
  FOG_TABLE_DATA, reads don't move the index, SCALE_3D_FN = 0 blocks writes
  (and garbles reads), and the power-on contents look like uninitialised RAM.
  86Box fills the table with 0xFF at reset and has no read path **[8]**,
  harmless since drivers load all 256 entries first. A PCI reset leaves the
  table alone; a cold power-up gives nearly but not exactly the same
  garbage each time (SRAM power-up state), so the contents are undefined.
- **Z to index.** The guide only says the interpolated Z indexes the table
  **[S]**. 86Box takes Z × 255 (Z clamped to 0–1.0), so 1.0 lands exactly on
  entry 255, and blends neighbouring entries by the fraction **[8]/[A]**. A
  plain lookup on the top 8 bits of Z (Z × 256), with no blend, is just as
  plausible. Also open: whether the Z is taken before or after it is
  quantised to the Z buffer's depth, and whether it is clamped.

**Test:** the readback part is done (pcipoke `rage128_3d_fog.py`). With
the 3D probes: a Z ramp across a
flat-shaded triangle over a table with a few sharp steps, fog colour
black and the pixel white, read back per pixel. Step positions give the
index mapping; ramps or hard edges between them settle blend vs lookup.

## Assumptions with no source beyond "the drivers work"

**PCI, bus mastering and the CCE**

- AGP_APER_OFFSET as an offset into the host AGP aperture, with the card's
  GART window fixed at 32 MiB.
- The PIO FIFO window as 0x1000–0x11FF. The guide calls all of
  0x1000–0x13FF "CCE FIFO direct access" **[S]**.
- 0x0740 reporting free FIFO entries in its low byte.
- PM4_STAT free count (64 in mode 7?). The guide gives the FIFO split per
  mode (192 dwords, 64 each for packets, vertices and indirect buffers in
  modes 7, 8 and 15) **[S]**, but not what PM4_STAT reports.
- GUI DMA register names (BM_QUEUE_STATUS 0x0A10, table at 0x0A50) and the
  copy direction for command values other than 0x28xxxxxx. The guide
  documents a system-to-VRAM transfer through BM_SYSTEM_TABLE, with a
  trigger code in the table address, but gives no addresses and no code for
  the other direction **[S]**.

**Display and VGA**

- MEM_VGA_WP_SEL / RP_SEL as two 32 KiB page numbers.
- CUR_OFFSET ignoring its low four bits. A cursor vertical offset shortens the
  image rather than skipping rows.
- The I2C engine bit assignments.

**2D engine**

- The CNTL packet brush operands are now in the guide **[S]** (one colour for
  FG_LA mono brushes, a BRUSH_Y_X dword when GMC bit 31 is set), apart from
  its contradiction over 24 bpp colour brushes (through the registers they
  take 4 bytes a brush pixel **[H]**). Not yet run on the card.
- PAINT's bottom-right corner being excluded. The two-corner form, and
  PAINT_MULTI's position and size, are in the guide **[S]**.
- The TRANS_BITBLT and POLYSCANLINES payloads: see contradictions 13 and 14.
- DP_CNTL DST_LAST_PEL deciding whether a CCE POLYLINE's final point is
  drawn (it does for register lines **[H]**). The point packing is in the
  guide **[S]**. The emulation's CCE POLYLINE uses its own Bresenham and
  starts its pattern at BRUSH_Y_X 20:16 like a register line; neither is
  checked for the packet.
- Copy direction for CCE BITBLT_MULTI. The microcode chooses on hardware.
- How a CCE HOSTDATA_BLT packet with fewer data dwords than its rectangle
  needs ends: like HOST_DATA_LAST (finished from the 8-dword buffer) or not.
  The guide's layout gives every bitmap its own dword count **[S]**.
- SCALE_PITCH units, 0x1A20 as the scaler source format, and blending only
  when MISC_3D_STATE_CNTL_REG sets a blend function.

- 2D writes not reaching the 3D context copies 0x1C80–0x1C8C. The copies are
  write-only, so a 3D draw has to tell.
- Where Z_EN and STENCIL_EN are, which GMC bit 27 clear should also clear
  per the manual.

**3D engine**

- Float colour components in vertex formats as 0.0–1.0.
- The texture level layout (from 86Box).
- CI4 nibble order.
- 0x1968 taking the palette entry number in its low byte. Mac OS 9 writes
  0x2000 there.
- The LOAD_PALETTE payload layout: see contradiction 15.
- The polygon stipple bit and row order.
- The TEX_CNTL_C bit 13 name. Its effect is confirmed on hardware.
- Sample position (pixel centre), the fill rule (top-left) and LOD
  computation.
- The setup engine's subpixel precision. Snapping positions to 1/16 pixel
  made no difference to anything tested, so the emulation uses full float
  positions.

## Not emulated at all

These are worth characterising on hardware if anyone has the time.

- Tiled scanout (CRTC_OFFSET_CNTL TILE_EN).
- The card's tile layout (2D and SURFACE windows, measured: the tile-row
  swap in [pci-and-apertures.md](pci-and-apertures.md)), DST_PITCH bits
  18:17 (the destination pitch multiplier), SURF_TRANSLATION_DIS and
  MM_DATA going through the windows. The emulation keeps the plain
  row-by-row layout for 2D, windows and 3D alike until 3D tiling has been
  checked on a card, since anything mixing them has to agree.
- CRTC2, and LVDS/TMDS panel scaling.
- Dithering (the guide describes an error-diffusion and a table mode
  **[S]**), table fog (contradiction 23), LOD bias, VQ/S3TC textures (datatype 0).
- The direct (non-CCE) setup engine. The Windows NT GDI GradientFill path
  programs RED_X_INC … ALPHA_START (0x1A40–0x1A6C). In ATI's XP driver
  6.13.10.5004 it is one 9-register burst from 0x1A40, after SCALE_3D_CNTL
  (0x1A00) = 0x82 and a GMC with bit 27 (GMC_3D_FCN_EN) and ROP 0xCC, for the
  two rectangle modes only (triangles go back to GDI) **[D]**. 86Box draws
  it as a 2D rectangle taking its colour from the 3D pipe **[8]**, which fits.
  Mac OS X's GL bundle also writes 0x1A40–0x1A60 and 0x1A88–0x1A90 in
  3-register bursts, purpose unknown **[D]**.
- Small-text GUI primitives and the NEXT_CHAR packet. The guide documents
  the SMALL_TEXT (0x93) and NEXT_CHAR (0x19) packet layouts **[S]**; 86Box
  implements both **[8]**.
- Trapezoids. No known driver uses them, so the emulation doesn't need
  them. The basic walk is measured (see [2d-engine.md](2d-engine.md)); still
  open: sub-pixel starts with non-zero error terms, BRES_SIGN on left-going
  edges, the pixel pipeline on trapezoids, the 0x1780–0x1794 set, and why a
  second trapezoid continuing the first left its registers one row short.
  The walker is probably what the setup engine rasterises triangles with,
  so the rest belongs with the 3D engine.
- The microcode's 24 bpp flag (SET_MODE_24BPP, 0x1F) **[S]**.
- Table fog (contradiction 23), and the texture-lighting stage (TEX_LIGHT_FN / ALPHA_LIGHT_FN)
  **[S]**.
- 2D brush codes 14 and 15 used directly. The card draws an odd mix of two
  brush formats (see [2d-engine.md](2d-engine.md)). Nothing is known to use it.
- The defects of mono expansion from memory: the first 16-byte block of a
  row (SRC_X = 0 or an unaligned row start), a clipping source scissor, and
  right to left. See [2d-engine.md](2d-engine.md). The guide calls the
  feature unsupported.
- Wrong-direction overlapping blits. On the card the result depends on a
  read-ahead race and doesn't always repeat. The emulation copies in strict
  pixel order.
- The DP_CNTL trapezoid bits (6 and 7) and anti-aliasing bits. (DST_LAST_PEL,
  BRES_SIGN and POLY_LINE are emulated for register lines.)
- Register lines with ERR/INC/DEC outside a Bresenham set-up (a positive
  starting ERR, a positive DEC, all three zero). Measured, no rule found.
- Scaler blocks: source tiling, the source start phase when filtering, YUV
  sources.
- WAIT_UNTIL actually stalling.
- The DVD sub-picture and motion compensation / IDCT blocks.
- The 3D register write protection while SCALE_3D_FN = 0.
- Registers 0x07A4 (bit 3 set by Mac OS 9 on families 0x510/0x512/0x520) and
  0x1804. Neither is named in the manual.

## Settled on a real card (2026-12-08)

Measured on an Apple OEM Rage 128 GL PCI (1002:5245 rev 00) in the pcipoke
rig. The details are in the other files, tagged **[H]**.

- **BAR2 (was contradiction 1):** 16 KiB, register file at +0 and +0x2000;
  CONFIG_REG_APER_SIZE 0x2000, CONFIG_REG_1_BASE BAR2 + 0x2000; the manual is
  right. APER_REG_ENDIAN swaps both register apertures and BAR1.
- **Power management (was 3):** D1, no D2, as the manual says.
- **Config mirror (was 11):** read-only, command register included. Mac OS X's
  write to 0x0F04 does nothing on a real card.
- **Reference crystal:** 29.498 MHz (FEI CXO-52B).
- **MM_INDEX** decodes 13 bits; **MM_DATA into VRAM** swaps reads but not
  writes.
- **Linear aperture endian mode 3:** both swappers ORed.
- **Power-on values:** PLL control bytes 0x03, AGP_PLL_CNTL 0x0C77_0000,
  MEM_SDRAM_MODE_REG 0x0030_0000; PLL control bits 5:3 read as 0; byte writes
  through CLOCK_CNTL_DATA touch only that byte.
- **Status 0x0290, capability pointer 0x5C, subsystem B530:0408, revision 0**
  straight from the card.

## Settled on a real card: the 2D engine (2026-12-09)

Measured with direct register writes in the pcipoke rig and checked against
the emulation by replaying the recorded accesses in MAME. The details are in
[2d-engine.md](2d-engine.md), tagged **[H]**.

- **DST/SRC_PITCH_OFFSET offset units (was contradiction 7):** 32 bytes for
  both.
- **Every pitch rounds down to a multiple of 16 bytes.** At 8 bpp an odd
  number of 8-pixel units loses 8 bytes per row.
- **DEFAULT_OFFSET and DST_OFFSET** keep bits 25:4.
- **Register readback:** the packed write-only forms (DST/SRC_PITCH_OFFSET,
  DST_Y_X, SC_TOP_LEFT, SC_BOTTOM_RIGHT) read 0. There are read masks on
  DP_DATATYPE, DP_MIX, DP_CNTL, CLR_CMP_CNTL, AUX_SC_CNTL and the default
  scissor, and the GMC reads bit 31 as 0. GMC bit 15 is DP_DATATYPE bit 31.
- **A GUI soft reset** changes no readable 2D register.
- **DST_X/DST_Y and SRC_X/SRC_Y** stay where they were after fills, blits and
  host data rectangles.
- **ROP3, fill directions, scissors and the write mask:** as described. All
  256 ROPs are right, the scissor edges are inclusive, and a backwards
  rectangle starts at its far corner.
- **Colour compare (was "not emulated"):** the GL has no HILITE or
  CMP_EQ_FLIP. CLR_CMP_SRC picks the destination test, the source test, both,
  or neither. Functions 2, 3, 6 and 7 always pass as source functions and
  never pass as destination functions. The source test reads the memory
  source, even in fills. Mac OS 9's transparent blits are unaffected.
- **Brushes (was probe item 6):**
  - The origin is X in 4:0 and Y in 12:8, added to screen coordinates.
  - 1×8 brushes are columns.
  - Undocumented codes 2/3 and 11 are 8×1 rows.
  - The 32-pixel mono brushes use the bit order per byte.
- **Blits:** a ROP without a source ignores SRC_X/SRC_Y and the source
  scissor. Wrong-way overlapping copies are undefined.
- **Host data (was probe items 7 and 15):**
  - One unpadded stream per rectangle through any HOST_DATAn register; data
    past the rectangle is dropped.
  - Mono: memory byte order, BYTE_PIX_ORDER per byte, packed or byte-aligned
    rows. Colour: packed little-endian pixels, 24 bpp as a 3-byte stream.
  - HOST_BIG_ENDIAN_EN: per pixel at 16 and 32 bpp, nothing at 8 bpp, never
    mono. The GMC keeps the bit.
  - Bottom to top works; right to left is scrambled (undefined).
  - HOST_DATA_LAST finishes a short rectangle from an 8-dword buffer that
    keeps its contents between transfers; it doesn't stop the transfer.
  - Without HOST_DATA_LAST, data goes in 4-dword units (mono starting at 8
    dwords or the rectangle's full count, colour at once); a partial unit
    leaves the engine waiting. VRAM access then hangs the bus, and a GUI
    soft reset recovers it.
- **24 bpp:** solid fills and colour host data work, pitch in 8-byte units
  (the rest of 24 bpp: see below).

## Settled on a real card: Bresenham lines (2026-12-14)

Measured the same way. Details in [2d-engine.md](2d-engine.md), tagged
**[H]**.

- **Register widths:** ERR/INC/DEC 20 bits, LNTH 14 bits, LNTH_SUB 18 bits
  (14.4, loading LNTH with its whole part), BRUSH_Y_X 4:0, 12:8 and 20:16,
  BRUSH_SCALE 15:0.
- **A plain GMC write sets DP_CNTL bits 0, 1 and 15.**
- **The walk:** the textbook step rule with ATI's set-up; a zero error steps,
  except with BRES_SIGN on X-major lines going down and Y-major lines going
  right, which makes a line and its reverse identical.
- **Registers after a line:** DST at the next position; DST_BRES_ERR one INC
  ahead of the error. LNTH 0x2000–0x3FFF draws nothing.
- **DST_LAST_PEL** adds a pixel at the end position.
- **S on a line** is the memory pixel at SRC_X/SRC_Y.
- **Line patterns:** every brush is read along the line from the pointer in
  BRUSH_Y_X 20:16, with the row from BRUSH_Y. The pointer reloads from BRUSH_X
  afterwards, or with POLY_LINE carries on for the mono pointer brushes.
  BRUSH_SCALE does nothing in 2D.

## Settled on a real card: GMC loads and scissors (2026-12-14)

Measured the same way. Details in [2d-engine.md](2d-engine.md) and
[3d-engine.md](3d-engine.md), tagged **[H]**.

- **GMC bits 28–30 (was contradiction 9):** loads at the write, never
  switches. Bit 28 clears all of CLR_CMP_CNTL; bit 29 clears the aux scissor
  enable bits only; bit 30 sets DP_WRITE_MASK and CLR_CMP_MSK. Writes after
  the GMC apply.
- **GMC bit 27 clear** clears SCALE_3D_FN.
- **GMC bits 0–3** load the defaults at the write; the default scissor loads
  all 14 bits.
- **The 3D context copies 0x1C80–0x1C8C** load their 2D twins with every side
  effect, DP_CNTL bits included, whatever SCALE_3D_FN is. They read 0.
- **Scissor edges** (main, source, default and aux) are 14-bit signed.
- **Aux scissors:** OR and NAND rectangles as described, edges inclusive,
  rectangle registers 14 bits.
- **Readback:** MISC_3D_STATE_CNTL_REG keeps 0xC7FF73FF, Z_STEN_CNTL_C
  0x07777076.

## Settled on a real card: mono expansion from memory (2026-12-14)

- **Was contradiction 18:** the card expands mono data from VRAM, against
  the guide. A source row is SRC_PITCH bytes rounded down to 16, pixel *x*
  is bit SRC_X + *x*, LSB first whatever BYTE_PIX_ORDER says. The defects
  (first block of a row, clipping source scissor, right to left) are
  described in [2d-engine.md](2d-engine.md) and not emulated.

## Settled on a real card: tiling (2026-12-14)

- The tile layout: 64×16-byte tiles, but every other tile row is swapped
  (XOR 1 or 5 on address bits 10 and 12, set by how far the pitch and the
  base are aligned), and pitches that aren't multiples of 64 still tile
  (overlapping). Rule and measurements in
  [pci-and-apertures.md](pci-and-apertures.md). 2D engine and windows
  agree; 3D not checked.
- Was checklist 14: DEFAULT_PITCH bit 16 is the default tile flag, DST_PITCH
  / SRC_PITCH bit 16 the tile flag, DST_PITCH bits 18:17 a sticky
  destination pitch multiplier (×2, ×4, ×1). DP_CNTL bits 3/4 do nothing.
- SURFACE windows: SURF_TRANSLATION_DIS honoured, MM_DATA translated,
  upper bound exclusive, register bits as in the table.

## Settled on a real card: 24 bpp (2026-12-14)

- The 16-byte pitch rounding applies at 24 bpp; HOST_BIG_ENDIAN_EN does
  nothing there; blits, lines, line patterns, ROPs, the write mask and host
  data (colour and mono) work as at other depths; tiles follow the measured
  layout with 8-byte pitch units.
- Different, and emulated: colour compare per byte, mono expansion from
  memory one bit per byte, colour brushes at 4 bytes a brush pixel, brush
  columns from the rectangle's left edge rounded down to 8. See
  [2d-engine.md](2d-engine.md), "24 bpp differences".
- Host data start rule (was checklist 16): colour data draws its 4-dword
  units at once; mono waits for 8 dwords or all of the rectangle's. Now
  emulated with the rest of the stall behaviour (units, GUI_STAT busy, the
  buffer's stored form, the soft reset's loss).

## Suggested probe checklist

To run on a real Rage 128 GL. Anything marked **[A]** in the other files is
fair game; these are the ones that matter most for an emulator.

Done: BAR sizes, the register aperture copies, the config mirror (items 1–3
of the original list), CONFIG_MEMSIZE, the reset values the Open Firmware
setup reads, and GUI_STAT after that setup (idle, 0x40 free FIFO entries).
The 2D register readback, fills, ROPs, scissors, write mask, colour compare
(item 13), brushes (item 6), blits and host data (items 7 and 15) were done
on 2026-12-09, Bresenham lines, the GMC loads (items 11 and 12), mono
expansion from memory, tiling (item 14), 24 bpp and the host data start rule
(item 16) on 2026-12-14 (see above).

1. What follows the image in the option ROM EEPROM (past 0x12800).
2. Reset values of every other register in 0x0000–0x01FF and of the PLL
   registers 0x00–0x3F.
3. CONFIG_CNTL revision bits, MEM_CNTL at power-on.
4. GUI_STAT, PM4_STAT and 0x0740 when idle, in each PM4_BUFFER_CNTL mode.
5. OFFSET_FLIP_CNTL behaviour.
6. The 3D stipple's BRUSH_Y_X fields and bit order (contradiction 4). The 2D
   brushes are done.
7. ~~HOST_BIG_ENDIAN_EN at 8/16/24/32 bpp, colour and mono~~: done.
8. A CCE PAINT vs PAINT_MULTI with known operands, to settle the
   inclusive/exclusive edges.
9. A textured triangle with known S/T, RHW and filters, read back pixel by
   pixel. This checks the sample position, fill rule, mip slot layout and
   CI4 nibble order.
10. Write 3D context registers with SCALE_3D_FN = 0 and read them back, to see
    which are protected.
11. ~~GMC bits 28–30~~: done (see above).
12. ~~The 3D context copies loading the 2D registers~~: done. Still open:
    whether 2D writes reach the copies (needs a 3D draw).
13. ~~Colour compare HILITE and CMP_EQ_FLIP~~: done. The GL has neither.
14. ~~What DEFAULT_PITCH bit 16 and DST_PITCH bits 18:16 do~~: done. Still
    open: the tile layout of 3D colour, Z and texture surfaces (needs a 3D
    draw).
15. ~~Host data~~, ~~Bresenham lines~~, ~~GMC load semantics~~, ~~mono
    expansion from memory~~, ~~tiling~~, ~~24 bpp~~: done. Trapezoids were
    cut back to register readback and a few simple shapes (log-only,
    rage128_2d_trap.py), since no driver uses them; the walker itself is to
    be probed as the 3D rasteriser.
16. ~~Whether a colour host data transfer stopped short of both 8 dwords and
    its full count draws nothing, as a mono one does~~: done, it doesn't
    wait (see "Settled: 24 bpp").
17. ~~Fog table readback and power-on contents (contradiction 23)~~: done
    (run 20261215-092351). The Z-to-index mapping waits for the 3D probes.
