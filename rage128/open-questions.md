# Open questions, contradictions, and tests for real hardware

What we know we don't know. Each item says what the sources say and what would
settle it. Many of these can now be settled with a real Apple OEM Rage 128 GL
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

### 4. BRUSH_Y_X layout

- The 2D pattern code takes Y from bits 12:8.
- Mac OS 9's 3D stipple writes Y in bits 20:16.
- The manual describes BRUSH_Y_X at 0x1474. Its field layout should settle
  which reading is right, so **check the manual first**.

### 5. PLL VCO range

- The manual gives 125–250 MHz.
- ATI's NT miniport falls back to 118–236 MHz with a 29.5 MHz reference.

The reference itself is settled (29.498 MHz on the Apple card, see below).

### 6. CONFIG_CNTL revision field width

- The manual gives CFG_ATI_REV_ID as 19:16.
- The emulation returns 20:16.

The Apple card reports PCI revision 0. ATI's Win9x driver only knows GL/VR
revisions 2 and 3.

### 7. DST/SRC_PITCH_OFFSET offset units

The manual's two descriptions disagree: 32-byte aligned vs 64-bit words. The
emulation uses 32-byte units for both, which works for every driver tested.
That suggests 32 bytes, at least for DST.

**Test:** blit from a SRC_PITCH_OFFSET with an odd 32-byte offset.

### 8. Conflicting notes on Mac OS 9's SETUP_CNTL

One emulation comment says Mac OS 9 writes SETUP_CNTL = 0. Another says it
sets TEXTURE_ST_DIRECT (bit 9). Re-check the RAVE engine's context emit
before relying on either.

### 9. GMC bits 28–30: loads or switches

- **Manual [M]:** WR_MSK_DIS "sets" the write masks to 0xFFFFFFFF.
- **Driver [D]:** Mac OS 9's text highlight sends a GMC with bits 28 and 30
  set, then writes CLR_CMP_* and DP_WRITE_MASK, and needs them to apply.
- **Emulation [A]:** writing the GMC loads CLR_CMP_CNTL = 0 and CLR_CMP_MSK =
  0xFFFFFFFF (bit 28), AUX_SC_CNTL = 0 (bit 29) and DP_WRITE_MASK =
  0xFFFFFFFF (bit 30). The CLR_CMP_MSK reset is inferred from the highlight
  sequence alone.

**Test:** set DP_WRITE_MASK, CLR_CMP_CNTL, CLR_CMP_MSK, the compare colours
and AUX_SC_CNTL to known values, write the GMC with bits 28–30 set, and read
them all back. Then write a mask after the GMC and check that a fill obeys it.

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

## Assumptions with no source beyond "the drivers work"

**PCI, bus mastering and the CCE**

- AGP_APER_OFFSET as an offset into the host AGP aperture, with the card's
  GART window fixed at 32 MiB.
- The PIO FIFO window as 0x1000–0x11FF.
- 0x0740 reporting free FIFO entries in its low byte.
- PM4_STAT free count (64 in mode 7?) and the FIFO depth per mode.
- GUI DMA register names (BM_QUEUE_STATUS 0x0A10, table at 0x0A50) and the
  copy direction for command values other than 0x28xxxxxx.

**Display and VGA**

- MEM_VGA_WP_SEL / RP_SEL as two 32 KiB page numbers.
- CUR_OFFSET ignoring its low four bits. A cursor vertical offset shortens the
  image rather than skipping rows.
- The I2C engine bit assignments.

**2D engine**

- The pattern origin (BRUSH_Y_X) is added to screen coordinates.
- The CNTL packet brush operands: one colour for FG_LA mono brushes, a
  BRUSH_Y_X dword when GMC bit 31 is set.
- PAINT takes two corners, where PAINT_MULTI takes a position and size.
- The TRANS_BITBLT payload: CLR_CMP_CNTL, CLR_CMP_CLR_SRC and CLR_CMP_CLR_DST
  between the GMC state and the blits.
- POLYSCANLINES spans as (x_right << 16) | x_left, right edge exclusive.
- POLYLINE points as (y << 16) | x, with DP_CNTL DST_LAST_PEL deciding whether
  the final point is drawn.
- Copy direction for CCE BITBLT_MULTI. The microcode chooses on hardware.
- Memory-source rectangles ignore SRC_X/SRC_Y and the source scissor when the
  ROP doesn't use the source.
- HOST_BIG_ENDIAN_EN swaps colour host data per pixel and leaves mono host data
  alone. 24 bpp behaviour is unknown.
- SCALE_PITCH units, 0x1A20 as the scaler source format, and blending only
  when MISC_3D_STATE_CNTL_REG sets a blend function.

- CLR_CMP_MSK being reset by GMC bit 28 (see contradiction 9).
- The 3D context copies 0x1C80–0x1C8C loading the 2D registers, and 2D writes
  not reaching the context copies.

**3D engine**

- Float colour components in vertex formats as 0.0–1.0.
- The texture level layout (from 86Box).
- CI4 nibble order.
- 0x1968 taking the palette entry number in its low byte. Mac OS 9 writes
  0x2000 there.
- The LOAD_PALETTE payload layout.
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
- CRTC2, and LVDS/TMDS panel scaling.
- Dithering, table fog, LOD bias, VQ/S3TC textures (datatype 0).
- The direct (non-CCE) setup engine. The Windows NT GDI GradientFill path
  programs RED_X_INC … ALPHA_START (0x1A40–0x1A6C) and a trigger that hasn't
  been decoded.
- Trapezoid and small-text GUI primitives, and the NEXT_CHAR packet.
- Colour compare function 7 (CMP_EQ_FLIP) and CLR_CMP_SRC values 2 ("Src and
  Dst") and 3 (HILITE). Their exact behaviour isn't documented.
- The DP_CNTL trapezoid, polyline and anti-aliasing bits.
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

## Suggested probe checklist

To run on a real Rage 128 GL. Anything marked **[A]** in the other files is
fair game; these are the ones that matter most for an emulator.

Done: BAR sizes, the register aperture copies, the config mirror (items 1–3
of the original list), CONFIG_MEMSIZE, the reset values the Open Firmware
setup reads, and GUI_STAT after that setup (idle, 0x40 free FIFO entries).

1. What follows the image in the option ROM EEPROM (past 0x12800).
2. Reset values of every other register in 0x0000–0x01FF and of the PLL
   registers 0x00–0x3F.
3. CONFIG_CNTL revision bits, MEM_CNTL at power-on.
4. GUI_STAT, PM4_STAT and 0x0740 when idle, in each PM4_BUFFER_CNTL mode.
5. OFFSET_FLIP_CNTL behaviour.
6. Mono 8×8 / 32×32 brush bit order and BRUSH_Y_X fields (draw a known pattern
   with nonzero origins, read VRAM back).
7. HOST_BIG_ENDIAN_EN at 8/16/24/32 bpp, colour and mono.
8. A CCE PAINT vs PAINT_MULTI with known operands, to settle the
   inclusive/exclusive edges.
9. A textured triangle with known S/T, RHW and filters, read back pixel by
   pixel. This checks the sample position, fill rule, mip slot layout and
   CI4 nibble order.
10. Write 3D context registers with SCALE_3D_FN = 0 and read them back, to see
    which are protected.
11. GMC bits 28–30: which registers they load, and whether writes after the
    GMC apply (contradiction 9).
12. Write DST_PITCH_OFFSET_C / DP_GUI_MASTER_CNTL_C / SC_*_C and read the 2D
    registers back, and the reverse.
13. Colour compare HILITE and CMP_EQ_FLIP: fill a rectangle holding two known
    colours with each mode and read VRAM back.
