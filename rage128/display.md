# Display: CRTC, PLL, DAC, cursor, overlay, interrupts, DDC

## VGA mode vs native mode

`CRTC_GEN_CNTL` (0x50) bit 24, EXT_DISP_EN, switches the display from the VGA
core to the native ("extended") CRTC **[M]**. While it's set, the VGA CRTC
registers don't drive the screen.

## CRTC_GEN_CNTL 0x50 **[M]**

| Bits | Field |
|------|-------|
| 0 | CRTC_DBL_SCAN_EN: each source line shown twice **[D]** (aty128fb) |
| 10:8 | PIX_WIDTH: 1 = 4 bpp, 2 = 8 bpp, 3 = 15 bpp (1555), 4 = 16 bpp (565), 5 = 24 bpp, 6 = 32 bpp. 7 is treated as direct RGB 3:3:2 **[A]** |
| 16 | CUR_EN, hardware cursor |
| 19:17 | CUR_MODE |
| 24 | EXT_DISP_EN |
| 25 | CRTC_EN |
| 26 | DISP_REQ_EN_B: default 1 = display requests **disabled** |

## CRTC_EXT_CNTL 0x54 **[M]**

| Bit | Field |
|-----|-------|
| 8 | HSYNC_DIS |
| 9 | VSYNC_DIS |
| 10 | DISPLAY_DIS |

aty128fb and the X.Org r128 driver blank (and do DPMS) by clearing CRTC_EN or
setting DISPLAY_DIS **[D]**. DISP_REQ_EN_B only gates the CRTC's memory
requests. It shouldn't be treated as a blank.

> **Emulation caveat:** blanking is currently *ignored*. Around its monitor
> sense, the Mac OS 9 ROM ndrv saves and restores CRTC_GEN_CNTL byte 3 with an
> unaligned 32-bit read. Under MAME, CRTC_EN ended up clear afterwards. That
> was judged to be a MAME core problem with unaligned accesses, not card
> behaviour.

## Timing **[D]** (aty128fb / r128)

| Register | Fields |
|----------|--------|
| `CRTC_H_TOTAL_DISP` 0x200 | H_TOTAL (8:0) and H_DISP (23:16), both in 8-pixel characters, minus 1 |
| `CRTC_H_SYNC_STRT_WID` 0x204 | Start in 11:0, in pixels: where the sync starts, less 8, plus 18 at 8 bpp, 9 at 15 and 16, 6 at 24 and 5 at 32 (X.Org r128). Apple's firmware, Mac OS 9 and Mac OS X do the same. With 8 bpp's value at 15 bpp the picture is too far left and loses its left edge **[H]**. Width in 21:16, in 8 pixels; bit 23: active low |
| `CRTC_V_TOTAL_DISP` 0x208 | V_TOTAL (10:0) and V_DISP (26:16), in lines, minus 1 |
| `CRTC_V_SYNC_STRT_WID` 0x20C | |
| `CRTC_PITCH` 0x22C | Pitch in units of 8 pixels **[M]** |
| `CRTC_OFFSET` 0x224 | Scanout start byte address, bits 24:0, bits 2:0 zero **[M]**. Bit 30 GUI_TRIG_OFFSET (read: flip pending). Bit 31 OFFSET_LOCK |
| `CRTC_OFFSET_CNTL` 0x228 | TILE_LINE (4:0), TILE_ALIGN (10:8), TILE_EN (15), OFFSET_FLIP_CNTL (16) **[M]** |

Pixel layout in VRAM is little-endian:

- 15 bpp is x1555;
- 16 bpp is 565;
- 24 bpp is packed B, G, R bytes;
- 32 bpp is xRGB8888.

In direct-colour modes **each component goes through the palette** (gamma), so
the palette has to be loaded with a ramp **[D]**.

### Page flipping

OFFSET_FLIP_CNTL **0 = flip at vertical blank, 1 = flip at any horizontal
blank** **[M]**. The card does that **[H]**, going by when CRTC_OFFSET bit 30 (flip
pending) clears:

- Clear: during the frame's **last line** (counter = V_TOTAL, 524 at 640×480), not when
  vertical blank starts.
- Set: within a line of the write.
- With OFFSET_LOCK (bit 31) set, never, until it's written clear.
- Writing the offset it already has is a flip too, and pends just as long.

The emulation does the same, but nothing tried on it so far flips pages.

Drivers do flips through the CCE: `WAIT_UNTIL`, `CRTC_GUI_TRIG_VLINE`,
`CRTC_OFFSET(_CNTL)`, `DST_OFFSET`. CRTC2 versions have bit 31 set in the
WAIT_UNTIL value **[D]**.

`CRTC_GUI_TRIG_VLINE` 0x218 **[M]**:

| Bits | Field |
|------|-------|
| 10:0 | START |
| 26:16 | END |
| 31 | Read: raster is in range |

Both ends are inclusive. The card doesn't compare the line with both: it **enters**
the window when the raster reaches START and **leaves** it after END **[H]**. So:

- A window set around the current line isn't entered until the next frame.
- One moved away while the raster is inside stays "in range" until its new END has
  passed. If the raster never gets there (END above V_TOTAL), it stays in range for good.
- START above END wraps around the end of the frame.

### Line counter and status

| Register | Notes |
|----------|-------|
| `CRTC_VLINE_CRNT_VLINE` 0x210 | Bits 10:0 are the line that raises the VLINE interrupt (written). Bits 26:16 read the current line **[D]** |
| `CRTC_CRNT_FRAME` 0x214 | 21-bit frame counter **[D]**. Counts during the last line (V_TOTAL) **[H]** |
| `CRTC_STATUS` 0x5C | Bit 0 = in vblank now, from late in the last visible line (V_DISP) to the end of the frame **[H]**. Bit 1 = VBLANK_SAVE, sticky, write 1 to clear **[D]**. Bit 2 = odd line, bit 3 = odd frame, changing at line 0 **[H]** |
| `SNAPSHOT_VH_COUNTS` 0x240, `SNAPSHOT_F_COUNT` 0x244 | Read 0 until a snapshot is taken: they don't follow the raster. Writing all ones to 0x240–0x24C took one, and SNAPSHOT's interrupt status stayed clear **[H]** |

## Pixel clock (PLL) **[M]**

PLL registers are reached through CLOCK_CNTL_INDEX/DATA (see the PCI notes).

| Index | Register |
|-------|----------|
| 01 | CLK_PIN_CNTL |
| 02 | PPLL_CNTL |
| 03 | PPLL_REF_DIV: M in 9:0. ATOMIC_UPDATE bit 15 (read = pending, write = trigger). REF_DIV_SRC 17:16 |
| 04–07 | PPLL_DIV_0–3: N in 10:0, post-divider in 18:16 |
| 08 | VCLK_ECP_CNTL: VCLK_SRC_SEL 1:0, where 3 = PPLL **[D]** |
| 09 | HTOTAL_CNTL |
| 0A | X_MPLL_REF_FB_DIV |
| 0B | XPLL_CNTL |
| 0C | XDLL_CNTL |
| 0D | XCLK_CNTL |
| 0E | MPLL_CNTL |
| 0F | MCLK_CNTL |
| 10 | AGP_PLL_CNTL |
| 12 | FCP_CNTL |
| 13 | PLL_TEST_CNTL |

`CLOCK_CNTL_INDEX` bits 9:8 (PPLL_DIV_SEL) choose which PPLL_DIV_n is in use. The card changes
over when the newly chosen PPLL_DIV_n is written with its update bit (15) set, not before **[H]**.

Post-divider encoding: 0 = /1, 1 = /2, 2 = /4, 3 = /8, 4 = /3, 6 = /6,
7 = /12 **[M][H]**. 5 is reserved in the manual. On the card it isn't a divider: the pixel clock becomes
33.4 MHz, close to but not the /6 of code 6 **[H]**. That should be the PCI clock **[A]**. VCLK_SRC_SEL 0 gives exactly
an eighth of it **[H]**.

PPLL_DIV_n keep bits 18:16 and 10:0. Bit 15, the update bit, reads 0 again soon after it's written. Writes without
PLL_WR_EN do nothing. There are 32 registers: 0x20–0x3F are the same ones again **[H]**.

```
PPllClk = N × ref / M        (VCO)
pixel clock = PPllClk / post
```

The guide **[S]** gives the feedback divider N as 128–255 and the usable post
dividers as 1, 2, 3, 4, 6, 8 and 12. Boards use a 29.50, 28.63 or 14.32 MHz
reference. Drivers take the reference, the reference divider and the PLL's
minimum and maximum output from the video BIOS's PLL block (offsets 0x0E,
0x10, 0x12 and 0x16; one sentence gives 0x18 for the minimum), so the guide
itself gives no VCO range.

The manual's legal VCO range is **125–250 MHz** **[M]**. ATI's NT miniport
instead falls back to a **118–236 MHz** VCO and reference divider 64 when it
finds no PLL block in the BIOS. It assumes a **29.50 MHz** reference crystal
then **[D]**.

The Apple OEM card's reference oscillator is marked "CXO-52B / 29.498MHz /
F.E.I." **[H]**, so drivers' 29.50 MHz is that crystal rounded. Its Open
Firmware driver sets 640×480 with PPLL_REF_DIV 0x23 and PPLL_DIV_0 0x0003_00EF:
29.498 MHz × 239 / 35 / 8 = 25.18 MHz **[D]**.

### PLL control registers at power-on

| Index                                    | After a reset |
|------------------------------------------|---------------|
| 01 CLK_PIN_CNTL                          | 0000_00F7     |
| 02 PPLL_CNTL, 0B XPLL_CNTL, 0E MPLL_CNTL | 0000_CC03     |
| 0C XDLL_CNTL                             | 000B_000B     |
| 10 AGP_PLL_CNTL                          | 0C77_0000     |
| 12 FCP_CNTL                              | 0000_0404     |
| 13 PLL_TEST_CNTL                         | 0000_0200     |
| the others, dividers included            | 0             |

The same after a PCI reset as after power-on **[H]**. In PPLL_CNTL bit 0 is PPLL_RESET and bit 1 PPLL_SLEEP
(X.Org r128 names) **[D]**; the Mac firmware treats the other two the same way **[D]**. Bits 5:3 of that byte read
back as 0 whatever is written **[H]**.

The Mac Open Firmware driver starts each PLL with a read-modify-write of byte
0: clear sleep, wait about 32 ms, then clear reset **[D]**. For AGP_PLL_CNTL it
clears bit 26 and sets bit 25 (0x0C77_0000 → 0x0A77_0000) **[D]**. Replaying
that sequence brings up a real card **[H]**.

Linux on PowerPC reads the dividers back, so an emulated card should come up
with plausible values, e.g. REF_DIV 0x40 and PPLL_DIV_3 = 0x0003_01B5 (VCO
201.4 MHz / 8 = 25.18 MHz) **[A]**.


## DAC and palette **[M]**

| Register | Notes |
|----------|-------|
| `PALETTE_INDEX` 0xB0 | Write index in 7:0, read index in 23:16 |
| `PALETTE_DATA` 0xB4 | A whole 24-bit entry: B 7:0, G 15:8, R 23:16. Each access advances the index |
| `DAC_CNTL` 0x58 | DAC_8BIT_EN bit 8 (else 6-bit). DAC_MASK 31:24 (reset 0xFF) |

The VGA DAC ports 3C6–3C9 use the same palette, with VGA-style 3-byte
sequencing **[A]**.

There are two 256-entry palettes, the second for CRTC2. `DAC_CNTL` bit 5
selects which one the ports access **[D]** (as on Radeon; CRTC2 isn't
emulated).

## Hardware cursor

64×64 at 2 bpp **[M]**.

| Register | Notes |
|----------|-------|
| `CUR_OFFSET` 0x260 | Image address in VRAM |
| `CUR_HORZ_VERT_POSN` 0x264 | X in 26:16, Y in 10:0 **[D]** |
| `CUR_HORZ_VERT_OFF` 0x268 | Hot-spot / clip offset: X in 21:16, Y in 5:0 **[D]** |
| `CUR_CLR0` 0x26C, `CUR_CLR1` 0x270 | 24-bit RGB colours |

Image format **[D]**: 16 bytes per row. The first 8 bytes are 64 AND bits, the
next 8 are 64 XOR bits, MSB first within each byte.

| AND | XOR | Pixel |
|-----|-----|-------|
| 0 | 0 | CUR_CLR0 |
| 0 | 1 | CUR_CLR1 |
| 1 | 0 | transparent |
| 1 | 1 | invert screen |

With double scan each cursor row is shown twice.

The guide **[S]** confirms the image format and colour table, and adds:

- the cursor is placed by its top-left corner, which is also the hot spot;
- CUR_HORZ_VERT_OFF trims a smaller cursor out of the 64×64 image (ATI's code
  writes 64 − width and 64 − height);
- with a negative position the chip doesn't show the cursor at all, so a
  cursor partly off the top or left edge needs the offsets and the image
  start adjusted instead.

**CUR_OFFSET low 4 bits are ignored** (the cursor is fetched in whole 16-byte
rows) **[A]**. Evidence: both Mac OS 9 ndrvs put the image at offset 64 and,
for a cursor clipped at the top, add a row offset that only works if the low
bits are dropped. The ROM ndrv adds yoff·2. The "ATI Driver Update" ndrv adds
(yoff·16) & 0xFF **[D]**. A vertical offset shortens the cursor from the top
rather than skipping rows at the bottom **[A]**.

## Overlay scaler (OV0)

The register names follow r128_reg.h. The semantics are what the drivers need
**[D]/[A]**.

| Register | Notes |
|----------|-------|
| `OV0_SCALE_CNTL` 0x420 | Bit 30 = overlay enable. Bit 31 = soft reset (self-clearing). Source format in 11:8 |
| `OV0_Y_X_START` 0x400, `OV0_Y_X_END` 0x404 | X in 10:0, Y in 26:16. End is exclusive |
| `OV0_VID_BUF0/1/2_BASE_ADRS` 0x440/0x444/0x448 | 16-byte aligned. Planar YUV uses buffer 0 for Y, 1 for U and 2 for V |
| `OV0_VID_BUF_PITCH0/1_VALUE` 0x460/0x464 | Luma pitch, chroma pitch |
| `OV0_H_INC` 0x480 | 4.12 fixed point, shifted left by `OV0_STEP_BY` − 1 (0x484, low 3 bits) |
| `OV0_V_INC` 0x424 | 6.20 fixed point |
| `OV0_P1_X_START_END` 0x494 | Bits 19:16 = first source pixel |
| `OV0_REG_LOAD_CNTL` 0x410 | Bit 3 (LOCK_READBACK) follows bit 0 (LOCK). Mac OS X spins on it before programming the overlay **[D]** |

Source formats used:

| Value | Format |
|-------|--------|
| 3 | RGB 1555 |
| 4 | RGB 565 |
| 6 | xRGB 8888 |
| 0x9 | Planar YUV 4:1:0 |
| 0xA | Planar YUV 4:2:0 |
| 0xB | Packed Y0 U Y1 V |
| 0xC | Packed U Y0 V Y1 |

Colour keying:

| Register | Notes |
|----------|-------|
| `OV0_GRAPHICS_KEY_CLR` 0x4EC / `_MSK` 0x4F0 | Graphics key |
| `OV0_VIDEO_KEY_CLR` 0x4E4 / `_MSK` 0x4E8 | Video key |
| `OV0_KEY_CNTL` 0x4F4 | Video key function in 2:0, graphics key function in 6:4. Bit 8 combines them with AND (set) or OR (clear) |

Key functions: 0 false, 1 true, 4 equal under the mask, 5 not equal. Where the
combined result is false, the overlay pixel replaces the graphics pixel.

## Interrupts **[M][H]**

`GEN_INT_CNTL` 0x40 enables. `GEN_INT_STATUS` 0x44 latches; write 1 to clear.

| Bit | Source |
|-----|--------|
| 0 | CRTC_VBLANK: late in the last visible line (479 at 640×480) **[H]** |
| 1 | CRTC_VLINE: at the **end** of the line in CRTC_VLINE_CRNT_VLINE **[H]** |
| 2 | CRTC_VSYNC: at the end of the line in CRTC_V_SYNC_STRT_WID, 11 lines after VBLANK at 640×480 **[H]** |
| 3 | SNAPSHOT |
| 16 | BUSMASTER_EOL |
| 17 | I2C |
| 18 | MPP_GP |
| 19 | GUI_IDLE: whenever the engine is idle **[H]** |
| 24 | VIPH |

Status bits 8 and 9 show CAP0/CAP1 activity. The card has one interrupt line
(INTA#).

On the card **[H]** (pcipoke `rage128_power.py`, run 20261228-110908):

- GEN_INT_CNTL keeps bits 0–3, 16–19 and 24.
- **Status bits latch whether they're enabled or not.** INTA# follows status AND enable: enabling a bit that is
  already pending asserts it at once.
- Acknowledged, the CRTC's bits stay clear until the next frame, even in the same line or during the blanking or
  sync pulse.
- **GUI_IDLE can only be acknowledged while the engine is busy.** Idle, it's set again at once, and with it enabled
  INTA# stays asserted. It's set after a reset.
- VLINE set to the line being displayed comes up at the end of that line. A line past V_TOTAL never does.
- Byte writes acknowledge only the bits in that byte.
- CRTC_STATUS bit 1 (VBLANK_SAVE) is a latch of its own: clearing one doesn't clear the other.
- A GUI soft reset clears none of them.

`GEN_RESET_CNTL` 0xF0 **[M]**:

| Bit | Reset |
|-----|-------|
| 0 | SOFT_RESET_GUI (resets the 2D/3D engines and the CCE packet state) |
| 8 | VCLK |
| 9 | PCLK |
| 10 | ECP |
| 11 | DISPENG_XCLK |
| 12 | MEMCTLR_XCLK |

## Monitor ID, DDC and I2C

### GPIO_MONID 0x68 **[M]**

This register drives the 4 MONID pins. Used for Apple monitor sense
(AppleSense), or bit-banged DDC.

| Bits | Field |
|------|-------|
| 3:0 | A (output values) |
| 11:8 | Y (pin levels, read) |
| 19:16 | EN (output enables) |
| 27:24 | MASK |

For DDC, **MONID2 = SCL and MONID1 = SDA**. A pin with EN set drives its A
value. Otherwise it floats high, and the monitor may pull SDA low.

`GPIO_MONIDB` 0x6C is the DDC interface on LCD-equipped boards **[M]**.

### I2C engine

The names follow r128/Radeon. The behaviour is modelled to what drivers poll
**[A]**.

| Register | Notes |
|----------|-------|
| `I2C_CNTL_0` 0x90 | Bit 0 DONE (write 1 to clear). Bit 1 NACK. Bit 5 soft reset (empties the FIFO). Bit 8 START (first FIFO byte is the slave address). Bit 10 RECEIVE. Bit 12 GO |
| `I2C_CNTL_1` 0x94 | Data byte count in 3:0 (0 = 16) |
| `I2C_DATA` 0x98 | 16-byte FIFO |

### Monitor modelling notes

The Mac OS 9 guest only offers **640×480**. The emulated monitor's DDC EDID
(slave 0x50) lists only 640×480 at 60/72/75 Hz, with range limits of
31–38 kHz / 59–76 Hz. Without DDC, the monitor ID sense pattern also only
reports 640×480.

Real Apple monitors may report other sense codes. The ROM ndrv probes
AppleSense before DDC.
