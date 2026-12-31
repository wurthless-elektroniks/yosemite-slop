# How the Mac drivers use the card

Behaviour seen from Apple/ATI drivers. This is what an emulated card has to
satisfy, and a source of hints about the hardware. Everything here is **[D]**
unless marked otherwise.

## The Apple OEM option ROM

Apple OEM Rage 128 GL:

- `ATY,Rom#` 113-57407-204
- `ATY,Card#` 109-57400-00
- `ATY,Fcode` 1.65

The ROM is a **single FCode image**: PCIR code type 1, with no x86 code. It is
0x12800 bytes (74 KiB) and carries the Mac OS ndrv `.Display_Rage128`
version 1.0.1.

The ndrv isn't stored as one block: the FCode builds the
`driver,AAPL,MacOS,PowerPC` property from 238 string literals of 252 bytes
(b" 0x12, length 0xFC), joined with encode-bytes (0x115) and encode+ (0x112)
tokens. The PEF starts at ROM offset 0x37D4; to extract it, start at the
b" at 0x37D2 and keep each literal's bytes, skipping the tokens in between.
That gives a 59,635-byte PEF with 50,712 bytes of code.

Dump: CRC32 `ab00bb87`, SHA1 `6c0153db8e0316c1c59a42b8f6c4d4c312c598b0`.
The dump ends at the image length given in the PCIR header. A read of a real
card's ROM BAR matches it over that length **[H]**. What follows in the EEPROM
hasn't been recorded.

Open Firmware sizes the expansion ROM BAR at 128 KiB on real hardware, which
matches the manual's BIOS_ROM field **[M]**.

The B&W G3 / Yikes! boot ROM has **no** Rage 128 driver of its own. The card's
FCode builds the display node and supplies the ndrv. So an emulated card
without this ROM gets no display under Open Firmware or Mac OS.

### What the FCode does to the card

Captured by running the real FCode in MAME on the B&W G3 to the Open Firmware
prompt, logging every config write and register access. Replaying the first
pass on a real card in an x86 rig (no Mac firmware) brings it up: VRAM works
and the GUI engine reports idle **[H]**.

**Pass 1, through the I/O BAR only.** BAR0 and BAR2 have no addresses yet, so
every register is reached through MM_INDEX/MM_DATA on BAR1:

1. CLK_PIN_CNTL, XCLK_CNTL, MCLK_CNTL, X_MPLL_REF_FB_DIV (0x007D_8B29).
2. XPLL then MPLL started: byte 1 of the control register set to 0x8D, then
   byte 0 read-modify-written to clear sleep, a wait, clear reset. Each step
   is followed by a fixed wait of about 32 ms; nothing is polled.
3. MCLK_CNTL, XDLL_CNTL (0x400A_400A then 0x4008_4008), an SDRAM mode-set
   pulse on MEM_SDRAM_MODE_REG bit 31, XCLK_CNTL 0x4412, PPLL_CNTL started,
   HTOTAL_CNTL, VCLK_ECP_CNTL, AGP_PLL_CNTL.
4. BUS_CNTL 0x7033_A340 (bus mastering off), BUS_CNTL1, DAC_CNTL
   0xFF00_0102, GEN_RESET_CNTL 0, HOST_PATH_CNTL (0x130) 0x7F, HW_DEBUG
   (0x128) 0x0C, GPIO_MONID, CRTC_GEN_CNTL.
5. Memory controller: MEM_CNTL 0x6000_4300, EXT_MEM_CNTL 0xD55A,
   MEM_INTF_CNTL 0, MEM_STR_CNTL 0x0033_3366, MEM_INIT_LAT_TIMER
   0x3FFF_FFFF, MEM_SDRAM_MODE_REG 0x0031_0031, CONFIG_MEMSIZE 16 MiB,
   MEM_ADDR_CONFIG 0x0002_0122, then two more mode-set pulses with an
   XDLL_CNTL toggle between them. (Register names for 0x128–0x154 from an
   early Linux `aty128.h`.)
6. DDA_CONFIG (0x2E0) 0x0107_03F8 and DDA_ON_OFF (0x2E4) 0x05E0_6F30, the
   display FIFO arbitration (names from Linux `aty128.h`), the pixel PLL for
   25.18 MHz, CRTC timing for 640×480, 8 bpp, pitch 640, offset 0, and the
   CRTC enabled with the display blanked (CRTC_EXT_CNTL DISPLAY_DIS).
7. DDC: about 15,800 GPIO_MONID accesses bit-banging I2C (MONID2 clock,
   MONID1 data) to read the 128-byte EDID.
8. Analog monitor sense: OVR_CLR (0x230) set to grey, DAC_CNTL bit 3 set,
   DAC_CNTL read back (bit 7 is probably the comparator output; unconfirmed),
   then OVR_CLR and DAC_CNTL put back.

**Pass 2, through BAR2**, after Open Firmware assigns the BARs: the memory
and DLL setup again, a 16-colour palette, the frame buffer cleared, the mode
set again and the console drawn.

The driver never writes CONFIG_CNTL, so it sets no byte swapping. Its reads,
apart from DDC and the monitor sense, check back values it has just written,
or feed read-modify-writes of the PLL control bytes, AGP_PLL_CNTL and
MEM_SDRAM_MODE_REG. Those make its writes depend on the card's power-on
values (see [display.md](display.md) and
[pci-and-apertures.md](pci-and-apertures.md)).

## Mac OS 9

There are three separate pieces of ATI code.

### 1. The ndrv (display driver)

There are two versions: the one in the card ROM, and the one installed by the
"ATI Driver Update" extension.

- **Monitor sense:** the ndrv probes the MONID pins (AppleSense) and DDC. With
  the emulated monitor it settles on **640×480**, since the sense code and the
  EDID only offer that.
- Around the sense, the ROM ndrv saves and restores **CRTC_GEN_CNTL byte 3
  with an unaligned 32-bit read**. If the host bridge or emulator mishandles
  unaligned access to a byte-addressable register, CRTC_EN ends up clear and
  the screen blanks. This was seen under MAME and judged a MAME core issue.
- **Engine set-up** (ROM ndrv): through its register-write helper, BUS_CNTL =
  0x7033A340, BUS_CNTL1 = 0xF, DAC_CNTL = 0xFF000102, GEN_RESET_CNTL = 0,
  0x130 = 0x50, 0x128 = 0xC, GUI_DEBUG0 = 0, WAIT_UNTIL = 0, DST_Y_SUB = 0,
  DST_X_SUB = 0. These are its only writes at 0x1400 and up; it has no
  drawing code and builds no packets **[D]**.
- **Cursor:** both ndrvs put the cursor image at VRAM offset 64. For a cursor
  clipped at the top they add a row offset to CUR_OFFSET: the ROM ndrv adds
  yoff·2, the ATI Driver Update one (yoff·16) & 0xFF. That only works if
  CUR_OFFSET's low 4 bits are ignored.

### 2. "ATI Graphics Accelerator" (QuickDraw acceleration)

All of its drawing goes through CCE packets via the resource manager.

Version 5.6.5 (1994–2002) keeps its code in `accl` resources, one PEF per
chip family: GraphicsAcceleration (mach64/Rage), GraphicsAccelerationPro,
GraphicsAccelerationLTPro, GraphicsAccelerationR128 and
GraphicsAccelerationR6 (Radeon), plus an `intr` GAInterfacePro. The R128
module (295,540 bytes of code) builds PAINT (0x91), BITBLT (0x92), POLYLINE
(0x95), PAINT_MULTI (0x9A) and TRANS_BITBLT (0x9C) packets, and
single-register Type 0 writes to DST_PITCH_OFFSET, DP_GUI_MASTER_CNTL,
DP_CNTL, DP_DATATYPE, DP_WRITE_MASK, CLR_CMP_MASK, PC_GUI_CTLSTAT,
HOST_DATA_LAST and a few others **[D]**.

- **Fills** use DP_SRC_SOURCE = memory with ROP 0xF0 (PATCOPY). SRC_X/SRC_Y
  are left wherever the last blit ended. The hardware must ignore the source,
  including the source scissor, when the ROP doesn't use it.
- **Transparent blits** use TRANS_BITBLT with CLR_CMP_CNTL = 0x0100_0005, keyed
  on the port's background colour. The GMC leaves CLR_CMP_CNTL_DIS clear. The
  compare stays enabled for following packets.
- **Text highlight** (seen when editing an icon name in the Finder). QuickDraw
  draws the text itself, pixel by pixel through the aperture. The accelerator
  then swaps the background (white) and highlight colours with four
  CNTL_PAINT_MULTI fills over the box, using the alpha byte (not displayed at
  32 bpp) as a scratch tag. Each sends a GMC of 0x72F0_36D0 (the last one
  0x32F0_36D0), then the compare and mask registers it uses, in the same
  indirect buffer:

  | # | CLR_CMP_CNTL | Compare colour | CLR_CMP_MSK | Brush | DP_WRITE_MASK | Effect |
  |---|---|---|---|---|---|---|
  | 1 | 0x500 (draw if ≠) | 0x00CC_CCFF | 0xFF00_0000 | 0x0000_0000 | 0xFF00_0000 | Clear every alpha byte |
  | 2 | 0x400 (draw if =) | 0x00FF_FFFF | 0x00FF_FFFF | 0x80CC_CCFF | not written | White becomes highlight, tagged with alpha 0x80 |
  | 3 | 0x400 | 0x00CC_CCFF | not written | 0x00FF_FFFF | 0x00FF_FFFF | Untagged highlight becomes white |
  | 4 | 0x400 | 0x80CC_CCFF | not written | 0x00CC_CCFF | not written (GMC bit 30 clear) | Tagged pixels get the highlight RGB |

  "Not written" means the value the GMC write loaded, or for fill 4's write
  mask and compare mask (GMC bit 30 clear), what fill 3 left. Black text
  matches none of the compares. The sequence only works because GMC bits 28
  and 30 are loads, not switches, and bit 30 also resets the compare mask to
  0xFFFFFFFF (fill 3), as a real card does **[H]**. See
  [2d-engine.md](2d-engine.md).
- **8×8 mono brush paints** show the CNTL header brush layout: BG then FG for
  an FG_BG brush, FG only for FG_LA, then the pattern, then BRUSH_Y_X if GMC
  bit 31 is set.
- **Host data:**
  - mono (glyphs, icons) is sent unswapped whatever HOST_BIG_ENDIAN_EN says;
  - colour is sent as big-endian pixels, with HOST_BIG_ENDIAN_EN set at 16 and
    32 bpp only;
  - CNTL_HOSTDATA_BLT always has the destination-clip GMC bit set.
- **POLYLINE** points are packed like DST_Y_X. The driver sets DP_CNTL
  DST_LAST_PEL around each polyline.

### 3. "ATI Rage 128 3D Accelerator" (RAVE engine)

This is a PEF extension, built 2002-09-03. It registers "ATI 3DRage QD3D Rave
Engine" and exports `TtRegister` / `TtDeRegister`.

- **All** VRAM/AGP allocation and command submission go through
  **ATIResManager** (`ARM_*`, `ARMQSSubmitList`). So 3D rendering is entirely
  CCE command buffers:
  - written little-endian;
  - at most 16384 dwords;
  - odd lengths padded with a Type 2 packet.
- Chip family comes from `ARM_GetVRAMInfo` field 52. Families seen: 0x500,
  0x510, 0x512, 0x520, 0x550, 0x560, 0x570. The driver rejects anything below
  0x500.
- Packets used:
  - Type 0 bursts (with ONE_REG);
  - 3D_RNDR_GEN_PRIM (0x25), with inline vertices;
  - 3D_RNDR_GEN_INDX_PRIM (0x23), with a vertex buffer and indices;
  - CNTL_HOSTDATA_BLT (0x94), CNTL_PAINT_MULTI (0x9A), CNTL_BITBLT_MULTI (0x9B);
  - CNTL_SCALING (0x96), 16 dwords, used to present frames rendered at a lower
    resolution.
- The full context load order is in [3d-engine.md](3d-engine.md).
- **Per-family workarounds:**
  - family 0x500 only: 35 dummy `FLUSH_1 = 0` writes before every primitive;
  - families 0x510/0x512/0x520: set bit 3 of register **0x07A4** (unnamed; not
    in the manual);
  - family 0x512: rewrites TEXTURE_CLR_CMP_MSK_C after every texture palette
    entry.
- **Texture palette:** 0x1968 = 0x2000 (entries kept as ARGB1555), then entries streamed
  to 0x196C.
- **Polygon stipple:** BRUSH_Y_X is rewritten per primitive as the stipple
  origin (X 4:0, Y 20:16). Rows are loaded bottom first.
- **Vertex formats:**
  - untextured: 0x6, 0x26, 0x36;
  - textured: 0x85, 0x87, 0x95, 0x97, 0xA5, 0xB5, …;
  - with a second texture: | 0x300.
- **Vertex fog** is computed on the CPU for every fog mode and passed in
  SPEC_F.
- **Page flips** go through the CCE: WAIT_UNTIL, CRTC(2)_GUI_TRIG_VLINE,
  CRTC(2)_OFFSET(_CNTL), DST_OFFSET.
  - WAIT_UNTIL values seen: 0x1 (CRTC_OFFSET), 0x4 (FE_CRTC_VLINE),
    0x8 (CRTC_VLINE), 0x400 (CMDFIFO).
  - The CRTC2 versions have bit 31 set. The VR/GL manual documents no CRTC2.
- **SURFACE windows** (0x0B00–0x0B3C) are programmed. Mac OS 9 is the only
  driver seen doing this. On a card they only translate with SURFACE_DELAY
  bit 8 (SURF_TRANSLATION_DIS) clear, and the tile layout has a tile-row
  swap the emulation doesn't do (see
  [pci-and-apertures.md](pci-and-apertures.md)); whether OS 9 clears bit 8
  hasn't been checked.

Games checked against a real card: **Unreal** (RAVE renderer, retail and patc
224) and **Nanosaur**. Under Mac OS X: **Chess** (OpenGL). See the "looks wrong but matches hardware" and
"performance reference" sections of [3d-engine.md](3d-engine.md).

Under Unreal:

- MAG_BLEND = 5;
- unused mip offset slots are left full of garbage;
- masked textures use TEX_CNTL_C bit 13;
- most world geometry is drawn with blending on and ONE/ZERO factors;
- textures can be uploaded over and over: in some pictures the same 128x128 texture goes to the same place 12 times, before each of 12 tiny additive
  triangles. That is 384 KB of uploads for 88 pixels, and it costs the card about 5 ms (see "Timing" in [3d-engine.md](3d-engine.md));
- some captures wait for the raster before the copy to the screen (CRTC_GUI_TRIG_VLINE = 0, WAIT_UNTIL = 8), others don't. Probably that's Unreal's
  DisableVSync setting, but it wasn't checked **[A]**.

Under Nanosaur, the leaves are cut out by TEX_CNTL_C bit 13 on 1555 textures,
with blending and the alpha test off.

### Resource manager CCE handling

- Free PIO entries are polled at **0x0740** bits 7:0 (or 8:0) before each
  submission. It needs at least 6, or the size of the submission.
- 0 is written to 0x0740 on CCE reset.
- PIO packets go to consecutive addresses from 0x1000, not alternating
  EVEN/ODD.
- On a **Beige G3** (card in a PCI slot), the same driver writes the FIFO at
  BAR2+0x5000 and HOST_DATA at BAR2+0x57C0–0x57DC, byte-reversed. See the BAR2
  question in [pci-and-apertures.md](pci-and-apertures.md).

## Mac OS X 10.4 (ATIRage128 kext, GL, 2D and DVD drivers 1.4.4)

- **Device match:** RE, RF, RK, RL, PE, PF, PR, TR, plus the Mobility LE/LF.
  It won't load on a PD.
- **Bus master enable** is set through the config mirror at MMIO 0x0F04.
- **CCE mode 7:** PIO primary queue, bus-mastered indirect and vertex buffers.
  - Before each submission it waits for ≥ 6 free entries in PM4_STAT. It
    **silently drops** the buffer if it never sees them.
  - INDOFF/INDSIZE are sent as one two-register Type 0 packet through the PIO
    FIFO.
  - Indirect-buffer addresses are plain GART offsets, masked to 25 bits.
- On PCI cards it sets **BM_CHUNK_0_VAL BM_PM4_RD_FORCE_TO_PCI**. GUI DMA also
  sets GLOBAL_FORCE_TO_PCI.
- **GART memory** is at card address 32 MiB (the same as Linux).
- Writes a **fence** stamp to GUI_SCRATCH_REG0 after each buffer.
- Writes 0x122 to 0x1744 (PC_GUI_MODE?).
- **Cursor:** a 32-bit ARGB image drawn with the scaler registers (SCALE_*,
  source format in 0x1A20). It's blended with MISC_3D_STATE_CNTL_REG =
  0x0054_0100 and clipped with SC_TOP_LEFT_C / SC_BOTTOM_RIGHT_C.
- **Overlay:** spins on OV0_REG_LOAD_CNTL LOCK_READBACK before programming.
- **What builds the packets:** the kext only relays and patches command
  buffers built in user space (a vendor token stream, token in the top byte,
  0x01–0x0E), and builds a few itself: BITBLT_MULTI (0x9B) and 0x31 around
  swaps and copies. The GA plugin (2D) exports r128Copy, r128CopyRegion,
  r128Fill, r128SolidLines, r128SolidScanlines and the cursor calls, and
  builds HOSTDATA_BLT, POLYLINE, SCALING, POLYSCANLINES, PAINT_MULTI and
  BITBLT_MULTI. The GL bundle builds 3D_RNDR_GEN_PRIM (0x25), SCALING,
  PAINT_MULTI and BITBLT_MULTI **[D]**.
- **Readback:** copies surfaces from VRAM to system memory with bus-master GUI
  DMA (descriptor table at 0x0A50, busy in 0x0A10 bit 27). See the 2D notes.
- **2D setup:** the kext soft-resets the GUI engine when it starts and never
  writes DP_GUI_MASTER_CNTL afterwards. Every 2D operation is set up through
  the 3D context copies: DP_GUI_MASTER_CNTL_C (for example 0x52CC_36FB:
  32 bpp, colour source from memory, SRCCOPY) and SC_TOP_LEFT_C /
  SC_BOTTOM_RIGHT_C, then SRC/DST_PITCH_OFFSET, SRC_X_Y, DST_X_Y and
  DST_WIDTH_HEIGHT as the trigger. An emulation that keeps the context copies
  for 3D only draws nothing.
- **Presenting the desktop:** the window server composes the screen in an
  off-screen buffer and copies it to the visible one with a full-screen
  SRCCOPY blit (1152×870 at that resolution), after CRTC_GUI_TRIG_VLINE and
  WAIT_UNTIL 0x8 (CRTC_VLINE).
- **OpenGL** (Chess): each window gets its own colour buffer, sized to the
  window with the pitch rounded up to 8 pixels. Its Z buffer has the same,
  often odd, pitch (Z_PITCH_C 0x2F and 0x5D seen). Vertex positions are
  relative to that buffer. Vertex formats 0x16, 0x87 and 0x97 are used, with
  triangle lists, fans and strips, Z_STEN_CNTL_C 0x3012 (24-bit Z with
  stencil, LESS), and stencil for the board's reflections.
- **Textures** use the "reverse order" mip layout.
- The **DVD player** uses the sub-picture (0x540–0x588) and motion
  compensation (0x1840–0x1898, IDCT at 0x1F80–0x1FBC) blocks. None of this is
  decoded.

## Other drivers worth disassembling

ATI's Windows 9x/NT4/2000/XP "Rage 128 driver 1.02" CD. Its **OpenGL ICD
carries ATI's own register name table**, which is the source of several names
used here. The NT display driver is the source of:

- the POLYSCANLINES layout;
- the 0x1F packet marker;
- the GDI GradientFill path, which programs RED_X_INC … ALPHA_START
  (0x1A40–0x1A60). See "Gradient rectangles" in 2d-engine.md.

Checked since, for trapezoid register use (none found, see
[2d-engine.md](2d-engine.md)): the NT4 driver 4.3.3261 (Aug 2001; packets
PAINT, HOSTDATA_BLT, POLYLINE, 0x96, 0x97, POLYSCANLINES, PAINT_MULTI,
TRANS_BITBLT, NEXT_CHAR, PLY_NEXTSCAN, SET_SCISSORS, SET_MODE_24BPP, 0x28;
DrvFillPath draws through POLYSCANLINES/PLY_NEXTSCAN) and the XP driver
6.13.10.5004 (Jan 2002, listed for the Rage 128 Pro; adds BITBLT, 0x25 and
0x31; DrvGradientFill accelerates only GRADIENT_FILL_RECT_H/V with two
vertices and one rectangle, and hands triangles to EngGradientFill) **[D]**.
