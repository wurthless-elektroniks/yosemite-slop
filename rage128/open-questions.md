# Open questions, contradictions, and tests for real hardware

What we know we don't know. Each item says what the sources say and what would
settle it. A measurement on the card settles a question even against ATI's
documentation. Many of these can now be settled with a real Apple OEM Rage 128 GL
in an x86 test rig (pcipoke); the ones it has settled are at the end.

## Contradictions between sources

Numbers are kept from earlier versions so references stay valid; settled items
have moved to the end.

### 5. PLL VCO range

- The manual gives 125–250 MHz.
- ATI's NT miniport falls back to 118–236 MHz with a 29.5 MHz reference.

The reference itself is settled (29.498 MHz on the Apple card, see below).

### 8. Conflicting notes on Mac OS 9's SETUP_CNTL

One emulation comment says Mac OS 9 writes SETUP_CNTL = 0. Another says it
sets TEXTURE_ST_DIRECT (bit 9). Re-check the RAVE engine's context emit
before relying on either. Both may be true: it writes 0 to SETUP_CNTL_PM4, which
is the same register **[H]**, and SETUP_CNTL later on.

### 10. Z_PITCH_C bit 0

- **86Box [8]:** bit 0 of the pitch is ignored.
- **Real card [H]:** Mac OS X's Chess draws cleanly with Z_PITCH_C = 0x2F,
  which only works if the pitch is 47 × 8. Settled in favour of using bit 0.
- **Measured [H]:** linear Z at pitches 4 to 7, 80 and 81 has rows exactly that many
  units of 8 pixels apart, with 16-bit and 24-bit Z (pcipoke `rage128_3d_depth.py`,
  `r128_depth_pitch`, run 20261227-202758).

How many bits the field has isn't known. The emulation takes 10, like the
DST_PITCH_OFFSET pitch field.

### 12. DAC_CNTL bit 7 and analog monitor sense

The Mac Open Firmware driver sets DAC_CNTL bit 3, puts a grey in OVR_CLR and
reads DAC_CNTL back. Bit 7 is probably the DAC comparator's output (as on
later ATI parts); the emulation always returns 0, so the firmware sees no
monitor there. **Test:** the same sequence on a card with and without a
monitor attached.

## Assumptions with no source beyond "the drivers work"

**PCI, bus mastering and the CCE**

- 0x0740 reporting free FIFO entries in its low byte. It doesn't on the card
  **[H]**, but Mac OS 9 checks it before each submission, so an emulator has to keep
  that check passing. What the register really is isn't known.
- What 0x1300–0x13FF leads to in the PIO modes.

**Display and VGA**

- MEM_VGA_WP_SEL / RP_SEL as two 32 KiB page numbers.
- CUR_OFFSET ignoring its low four bits. A cursor vertical offset shortens the
  image rather than skipping rows.
- The I2C engine bit assignments.

**2D engine**

- Where Z_EN and STENCIL_EN are, which GMC bit 27 clear should also clear
  per the manual.

**3D engine**

- The TEX_CNTL_C bit 13 name. Its effect is confirmed on hardware.

## Not emulated at all

These are worth characterising on hardware if anyone has the time.

- Tiled scanout (CRTC_OFFSET_CNTL TILE_EN).
- DST_PITCH bits 18:17 (the destination pitch multiplier), SURF_TRANSLATION_DIS and
  MM_DATA going through the SURFACE windows, and tiles with a pitch that isn't a multiple of 64
  bytes.
- CRTC2, and LVDS/TMDS panel scaling.
- VQ textures (datatype 0). No known driver uses them, so not worth working on. The GL has no S3TC.
- The direct (non-CCE) setup engine with textures or Z. Gradient rectangles are done (see "Settled: gradient rectangles").
- Trapezoids. No known driver uses them, so the emulation doesn't need
  them. The basic walk is measured (see [2d-engine.md](2d-engine.md)); still
  open: sub-pixel starts with non-zero error terms, BRES_SIGN on left-going
  edges, the pixel pipeline on trapezoids, the 0x1780–0x1794 set, and why a
  second trapezoid continuing the first left its registers one row short.
  The walker is probably what the setup engine rasterises triangles with,
  so the rest belongs with the 3D engine.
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
- What 3D state does to the scaler's filter (see "Settled: the scaler").
- WAIT_UNTIL's waits for the overlay and for bus master channels other than GUI DMA's (bits 4–6, 8, 9 and 11, see
  [2d-engine.md](2d-engine.md)).
- The DVD sub-picture and motion compensation / IDCT blocks.
- The write protection while SCALE_3D_FN = 0 (SOLID_COLOR, WINDOW_XY_OFFSET and the fog
  table).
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
  [pci-and-apertures.md](pci-and-apertures.md). 2D engine, windows, and 3D's Z buffers
  and textures agree.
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

## Settled on a real card: the CCE in PIO mode (2026-12-27)

pcipoke `rage128_cce_pio.py`, with the Mac microcode. Details in
[cce-pm4.md](cce-pm4.md), tagged **[H]**.

- **FREERUN** (question 24): needed in PIO modes too, but already set after
  power-up. That's why Mac OS 9 gets away with never writing it. Not checked:
  whether a PCI reset sets it again once a driver has cleared it.
- **FIFO depths:** 192, 128 or 64 entries by mode, as in r128_reg.h. PM4_STAT 11:0
  is the free count.
- **0x0740** isn't a free count.
- **PIO window:** 0x1000–0x12FF, and address bit 2 has to match the dword's place
  in the stream. No padding needed.
- **Microcode store:** 5 + 32 bits a word, one address for reads and writes, kept
  over a soft reset, garbage at power-up.
- **Packets:** Types 0, 1 and 2 and NOP work as described in every PIO mode;
  PAINT_MULTI's rectangles are x, y, width and height, right and bottom exclusive.

## Settled on a real card: the 2D packets (2026-12-27)

pcipoke `rage128_cce_2d.py`, with both the Mac microcode and Windows XP's (the same
results except for 0x28). Details in [cce-pm4.md](cce-pm4.md), tagged **[H]**.

- **POLYSCANLINES (was contradiction 13):** the guide's layout, with an entry count;
  span ends aren't drawn.
- **TRANS_BITBLT (was 14):** any number of blits, X in the high half. The guide is
  wrong.
- **LOAD_PALETTE (was 15):** the first dword is the source datatype and the entries
  start at 0. They're kept as RGB565.
- **Scaler dword 6 (was 16):** the source start in half pixels, as 86Box has it.
- **Header fields (was 17):** every packet carries the dwords its GMC bits 0–3 ask
  for, with a source or without.
- **PAINT:** the bottom-right corner isn't drawn.
- **HOSTDATA_BLT short of data:** finished from the 8-dword buffer, as with
  HOST_DATA_LAST.
- **SMALL_TEXT:** signed offsets, height in 31:24. **NEXT_CHAR** works after a
  header-only packet.
- **POLYLINE:** each segment without its end point; the brush pattern starts at 0 and
  runs on.
- **SET_MODE_24BPP:** scales X in packet scissors to byte columns.
- **Colour brushes:** 4 bytes a pixel at 24 bpp, and 16 dwords for the 8-pixel ones at
  24 and 32 bpp. The guide has 8 at 32 bpp.
- **0x1968 bits 13:12:** how palette entries are stored: as is, RGB565, ARGB1555 or
  ARGB4444 (see [3d-engine.md](3d-engine.md)).
- **4 bpp scaler sources:** a byte per texel, index in the low nibble.
- **TRANS_SCALING:** the key is compared with the neighbouring pixel.

Still open here: how colour brushes in packets draw at 24 bpp, and packets 0x26 and 0x27.

## Settled on a real card: WAIT_UNTIL and flips (2026-12-27)

pcipoke `rage128_wait_until.py`, with the Mac microcode. Details in
[2d-engine.md](2d-engine.md) (WAIT_UNTIL) and [display.md](display.md), tagged **[H]**.

- **OFFSET_FLIP_CNTL (was contradiction 2):** as the manual says, 0 flips at the end of
  the frame and 1 at once.
- **WAIT_UNTIL:** stalls the command FIFO until all its conditions hold in the same
  line. Edges only count once the wait has started, and each ends one wait.
- **Bit 10:** waits for its count of entries behind it.
- **CRTC_GUI_TRIG_VLINE:** the window is entered at START and left after END, whatever
  line it was set on.

Still open here: bit 11 while an overlay flip is pending, and bits 4–6, 8 and 9 while their own bus master channels are
busy. Bit 7 is settled, see "bus mastering" below.

## Settled on a real card: how a triangle is drawn (2026-12-27)

pcipoke `rage128_3d_tri.py`, with the Mac microcode, at 32 bpp. Details in
[3d-engine.md](3d-engine.md), tagged **[H]**.

- **Coverage:** positions are cut to 1/16 pixel, or 1/4 with 2 sub-pixel bits, and pixels
  sampled at their centre. The top-left rule decides ties. Exact on every triangle tried,
  and in whole pictures from Nanosaur and Chess (`rage128_scenes.py`).
- **Tiling:** Z buffers and textures are laid out as in 2D.
- **Colours:** floats × 256, cut and clamped. Interpolated at the pixel's centre and cut.
- **Solid shading** uses SOLID_COLOR, against the guide and 86Box.
- **SETUP_CNTL:** the vertex walker replaces its COLOR_FCN. SETUP_CNTL_PM4 is another way
  to write it.
- **SCALE_3D_CNTL and MISC_3D_STATE_CNTL_REG** share their fields.
- **Write protection (was checklist 10):** only SOLID_COLOR, WINDOW_XY_OFFSET and the
  fog table.
- **As assumed:** the vertex formats, culling, strips and fans, texture mapping and
  perspective, and the mip slot order.
- **Flat shading by the first vertex** is Direct3D's: *v[i]* in a strip, *v[i + 1]* in a fan.
  86Box and the emulation took others.

## Settled on a real card: textures (2026-12-27)

pcipoke `rage128_3d_tex.py`, with the Mac microcode, at 32 bpp. Details in
[3d-engine.md](3d-engine.md), tagged **[H]**.

- **Was contradiction 20:** MIN_BLEND 4 blends the nearest texels of two levels, as 86Box has it.
- **Bilinear filter:** 4-bit weights, with exact rounding.
- **Level of detail:** the largest of the four derivatives, a cheap logarithm, a signed bias, rounded up to sixteenths.
- **Wrap mode 3** is OpenGL's old GL_CLAMP.
- **Border colour** (run 20261231-131131): A, Y, U, V from the top byte down for Y8 and YUV textures, blended before the conversion to RGB.
- **Datatypes:** all but 0 known. CI4 takes a byte a texel, RGB888 isn't supported, YUV is converted.
- **Tiling:** bit 31 of an offset, with the 2D engine's swap of tile rows.
- **Alpha mask** between two mip levels.
- **Offset bit 30** alone: the same tiles, filled with blocks of 64 bytes.

## Settled on a real card: the pixel pipeline (2026-12-27)

pcipoke `rage128_3d_pipe.py`, runs 20261227-173626 and -174713, with the Mac microcode. Details in
[3d-engine.md](3d-engine.md), tagged **[H]**.

- **Alpha test (was contradiction 19):** 0 never, 1 <, 2 <=, 3 ==, 4 >=, 5 >, 6 !=, 7 always, as 86Box and the guide's
  3D chapter have it.
- **Combiners (was 21):** the guide is right about function 13, the secondary unit's inputs and the reserved factors.
- **Table fog (was 23):** Z·256, two entries blended in sixteenths, before Z is cut to the Z buffer's depth.
- **Arithmetic:** 8-bit whole numbers from vertex to pixel. Every rounding is known.
- **Texture lighting, ALPHA_COMB_FCN, ROUND_EN and both kinds of dithering:** as the guide says, now with numbers.
- **2D writes reach the 3D context:** the registers exist once.

- **Colour key** (run 20261227-190100): TEX_CNTL_C bit 12 and CLR_CMP_FCN_3D have to be on together, with the raw texel in CLR_CMP_CLR_3D.

Still open here: what reserved combiner codes do in the
secondary unit.

## Settled on a real card: depth (2026-12-27)

pcipoke `rage128_3d_depth.py`, run 20261227-182721. Details in [3d-engine.md](3d-engine.md), tagged **[H]**.

- **Z_PIX_WIDTH 2 (was contradiction 22):** a 32-bit Z buffer, as the guide says. 3 writes nothing.
- **Interpolation of Z:** known to the last bit, but for the order of a strip's vertices.
- **Perspective:** only for texture coordinates.
- **Stencil write mask:** as expected.

For colours and texture coordinates see "interpolation" below.

## Settled on a real card: the scaler (2026-12-28)

pcipoke `rage128_2d_scaler.py`, runs 20261228-081447, -082859 and -083616, by direct register writes. Details in
[2d-engine.md](2d-engine.md), "Scaler registers", tagged **[H]**.

- **It's the 3D engine's texture unit**, with its formats, filter, combiner, blending, keys and dithering, and
  some of its registers.
- **Tiled sources:** only through PRIM_TEX_0_OFFSET_C, not in packets.
- **SCALE_PITCH** counts 8 texels; **0x1A20** is the source format.
- **Blending** needs TEX_CNTL_C bit 9, and the texel's alpha SCALE_3D_CNTL bit 30.
- **Increments** are 16.16, not 4.12 as the guide has them. **0x19D8** writes the accumulators.
- **SCALE_SRC_HEIGHT_WIDTH** is where the source ends; 0 is no end.
- **YUV 4:2:2:** blended first, then converted.
- **TRANS_SCALING's wrong pixel:** at every depth and scale, but only in rectangles that start at an odd pixel.

- **Wrap mode 3 (border) for T**, left in PRIM_TEX_CNTL_C by 3D drawing, puts the border colour in the filter's upper row.

The 3D engine's filter treats 4:2:2 chroma the same way (run 20261228-121444).

Still open here: what a filtered rectangle's first column is compared by if it starts at an odd pixel.

## Settled on a real card: gradient rectangles (2026-12-28)

pcipoke `rage128_2d_gradient.py`, runs 20261228-095202 and -095501. Details in [2d-engine.md](2d-engine.md), "Gradient
rectangles", tagged **[H]**.

- **0x1A40–0x1A9C** are the interpolators: eight of them, step across, step down and start each.
- **Any 2D rectangle** takes its colours from them with SCALE_3D_FN 2 or 3 and a ROP that uses the source.
- **Mac OS X's OpenGL** writes the red, green, blue and alpha ones. So that's what its bursts to 0x1A40 and 0x1A88 are.

Still open: textured rectangles, which hang.

## Settled on a real card: interpolation (2026-12-28)

pcipoke `rage128_3d_interp.py`, run 20261228-121444. Details in [3d-engine.md](3d-engine.md), tagged **[H]**.

- **Colours, specular colour and fog:** known to the last bit.
- **Z:** the products are cut before they're subtracted. That explains what was left over in Chess and in Unreal's Vortex Rikers.
- **0x1AA0–0x1AB4** are Z's interpolator, and **0x1B00–0x1BFC** the setup engine's vertices.
- **MAG_BLEND 2** is nearest in the secondary unit too, not linear as in 86Box.
- **Vertex buffers** (packet 0x23) need bus mastering on, even if they're in VRAM. Without it the CCE waits for ever.

- **Texture coordinates:** known to the last bit too, with the card's table for 1/Q (runs 20261228-123144, -123205, -124119).
- **0x23's second dword** does nothing. Float colours don't work from vertex buffers (runs 20261228-123224, -124220).

Still open: what a Q of 0 or less does, and which other float fields vertex buffers don't take (specular, fog, S2/T2).

## Settled on a real card: power-on and interrupts (2026-12-28)

pcipoke `rage128_power.py`, runs 20261228-110908 and -111407. Details in [pci-and-apertures.md](pci-and-apertures.md)
("Values after a reset") and [display.md](display.md), tagged **[H]**.

- **Reset values** of the registers and PLLs. Much of the engine's state survives a PCI reset.
- **Chip revision:** CONFIG_CNTL has 2, though the PCI revision is 0. The Win9x driver knows 2 and 3.
- **Post divider 5** isn't /16 but the PCI clock.
- **VBLANK and VSYNC** are 11 lines apart. **GUI_IDLE** is set all the time the engine is idle.
- **The ROM past 0x12800** is empty: zeros, but for 0x10 every 422 bytes.

- **Another PPLL_DIV_n** takes effect when it's written with its update bit set.
- **FREERUN** is set by a GUI soft reset as well as by a PCI reset.
- **CRTC_STATUS** bits 2 and 3: odd line and odd frame (run 20261228-112108, as the two above).

## Settled on a real card: bus mastering (2026-12-28)

pcipoke `rage128_bm.py`, runs 20261228-113931, -114726 and -115341. Details in [cce-pm4.md](cce-pm4.md) and
[2d-engine.md](2d-engine.md) ("Bus-master GUI DMA"), tagged **[H]**.

- **The PCI GART** serves command fetches only, for all 32 MiB, and keeps one page's translation.
- **Indirect buffers and the ring** work as the guide says, but for the ring's wraparound, which is broken as Linux has it.
- **GUI DMA** copies both ways, chosen by bit 0 of the table's address, and is probably VIP channel 3.
- **2D, vertices and textures** in system memory don't work with the PCI card.

Still open: what other bus master channels do, and all of this on an AGP card.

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

1. ~~What follows the image in the option ROM EEPROM (past 0x12800)~~: done, nothing.
2. ~~Reset values of every other register in 0x0000–0x01FF and of the PLL
   registers 0x00–0x3F~~: done (pci-and-apertures.md, display.md).
3. ~~CONFIG_CNTL revision bits, MEM_CNTL at power-on~~: done, 2 and 0x0800_0300.
4. ~~GUI_STAT, PM4_STAT and 0x0740 when idle, in each PM4_BUFFER_CNTL mode~~:
   done (see "Settled: the CCE in PIO mode").
5. ~~OFFSET_FLIP_CNTL behaviour~~: done (see "Settled: WAIT_UNTIL and flips").
6. ~~The 3D stipple's BRUSH_Y_X fields and bit order (contradiction 4)~~: done, as in
   2D, and only with a ROP that uses the pattern (3d-engine.md).
7. ~~HOST_BIG_ENDIAN_EN at 8/16/24/32 bpp, colour and mono~~: done.
8. ~~A CCE PAINT vs PAINT_MULTI with known operands~~: done, both exclude the right
   and bottom edges.
9. ~~A textured triangle with known S/T and RHW: sample position, mip slot
   layout, filters, the fill rule for a centre exactly on an edge, CI4~~: done.
10. ~~Write 3D context registers with SCALE_3D_FN = 0 and read them back, to see
    which are protected~~: done.
11. ~~GMC bits 28–30~~: done (see above).
12. ~~The 3D context copies loading the 2D registers~~: done. ~~Whether 2D
    writes reach the copies~~: done, they're the same registers.
13. ~~Colour compare HILITE and CMP_EQ_FLIP~~: done. The GL has neither.
14. ~~What DEFAULT_PITCH bit 16 and DST_PITCH bits 18:16 do~~: done. Still
    open: the tile layout of 3D colour surfaces and scanout.
15. ~~Host data~~, ~~Bresenham lines~~, ~~GMC load semantics~~, ~~mono
    expansion from memory~~, ~~tiling~~, ~~24 bpp~~: done. Trapezoids were
    cut back to register readback and a few simple shapes (log-only,
    rage128_2d_trap.py), since no driver uses them; the walker itself is to
    be probed as the 3D rasteriser.
16. ~~Whether a colour host data transfer stopped short of both 8 dwords and
    its full count draws nothing, as a mono one does~~: done, it doesn't
    wait (see "Settled: 24 bpp").
17. ~~Fog table readback and power-on contents (contradiction 23)~~: done
    (run 20261215-092351). ~~Z to index~~: done (20261227-173626).
18. ~~3D timing: fill rate by texture, filter, blend and depth mode and by colour
    depth, the cost of each triangle, and what a texture or state change adds~~:
    done (3d-engine.md, "Timing"), lines, points and pictures fetched over PCI
    included. Vertex buffers (0x23) and AGP cards aren't measured.
