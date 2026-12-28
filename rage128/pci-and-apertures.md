# PCI, apertures and memory layout

## Variants and PCI IDs

Vendor 0x1002 (ATI). The device ID is two ASCII letters, as on other ATI parts.
Class 0x030000 (VGA).

| ID | Letters | Part | Bus | Notes |
|----|---------|------|-----|-------|
| 0x5245 | RE | Rage 128 GL | PCI | 312+16 BGA **[M]** |
| 0x5246 | RF | Rage 128 GL | AGP 1x/2x | 312+16 BGA **[M]** |
| 0x524B | RK | Rage 128 VR | PCI | 256+16 BGA **[M]** |
| 0x524C | RL | Rage 128 VR | AGP | 256+16 BGA **[M]** |
| 0x5044 | PD | Rage 128 Pro | PCI | |
| 0x5046 | PF | Rage 128 Pro | AGP 4x | |

ATI's Windows 2000 miniport knows 43 IDs in four families **[D]**:

- Rage 128: RE/RF, RK/RL/RM
- Rage 128 4X: SE–SH, SK–SN
- Rage 128 Pro: PA–PX, cycling PCI / AGP 2x / AGP 4x
- Rage 128 Pro II/Ultra: TF, TL, TR–TU

The Mac OS X 10.4 accelerator matches only RE, RF, RK, RL, PE, PF, PR, TR and
the Mobility LE/LF. So it won't load on a PD **[D]**.

**Apple OEM Rage 128 GL** (`ATY,Rage128y`), from a Power Mac G4 (PCI Graphics)
ioreg dump **[D]**:

- 1002:5245, revision **0x00**;
- config dword 0x2C (subsystem) = 0xB530_0408;
- 16 MiB SDRAM.

The card reports all three itself, with no Mac firmware run: the IDs, revision 0
and subsystem B530:0408 come straight from config space, and 16 MiB of VRAM
reads back after the Open Firmware setup **[H]**.

ATI's Win9x driver only knows Rage 128 GL/VR revisions 2 and 3 **[D]**. CONFIG_CNTL on the Apple card has 2 **[H]**.

The emulation gives the VR 8 MiB, the GL 16 MiB and the Pro 32 MiB as
defaults **[A]**. CONFIG_MEMSIZE allows up to 32 MiB of VRAM **[M]**.

## Configuration space

| Offset | Contents |
|--------|----------|
| 0x04 | Status after reset: capabilities list, medium DEVSEL. The PCI GL is fast-back-to-back capable but **not** 66 MHz capable: status 0x0290 **[D][H]**. AGP parts: 0x0230 **[A]** |
| 0x2C | Subsystem IDs, set by writing ADAPTER_ID_W at cfg 0x4C **[M]** |
| 0x34 | Capabilities pointer: 0x50 on AGP parts **[M]**, 0x5C on PCI parts **[M][H]** |
| 0x3C | Interrupt pin A, MIN_GNT 0x08, MAX_LAT 0x00 **[H]** |
| 0x50 | AGP capability: ID 2, next 0x5C, **revision 2.0** **[H]** (the manual has 1.0). The PCI card has it too, but its pointer at 0x34 skips it |
| 0x54 | AGP status: RQ depth 0x1F (31:24), SBA (bit 9), rates 1x/2x (0x3) **[H]**, or 1x/2x/4x (0x7) on the Pro **[A]** |
| 0x58 | AGP command, 0x0000_0200 after reset **[H]**. Writable bits 0x1F00_0307 **[A]** |
| 0x5C | Power management capability: ID 1, last in the list, D0/D1/D3 and **no D2** **[M][H]** |
| 0x60 | PMCSR, power state in bits 1:0 |

The register aperture holds a **read-only image of config space at MMIO
0x0F00–0x0FFF** **[M]**. Every dword matches config space, it takes 8-, 16- and
32-bit reads, and it really is read-only: writes to the command register
(0x0F04) and the interrupt line (0x0F3C) through it don't take **[H]**. Mac OS X
writes bus-master enable to 0x0F04 **[D]**. On a real card that does nothing,
so it must set the bit through config space as well.

## BARs

| BAR | Size | Contents |
|-----|------|----------|
| BAR0 `MEM_BASE` | 64 MiB, prefetchable (bits 31:26) **[M][H]** | Linear aperture 0 at +0, aperture 1 at +32 MiB. Both map the same VRAM with separate byte swappers. `CONFIG_APER_0_BASE` (0x100) reads BAR0, `CONFIG_APER_1_BASE` (0x104) BAR0 + 32 MiB and `CONFIG_APER_SIZE` (0x108) 32 MiB **[M][H]** |
| BAR1 `IO_BASE` | 256 bytes **[M][H]** | I/O window onto MMIO 0x00–0xFF, byte-accessible, including MM_INDEX/MM_DATA, so every register is reachable through I/O **[M][H]** |
| BAR2 `REG_BASE` | **16 KiB** (bits 31:14) **[M][H]** | The 8 KiB register file twice: register aperture 0 at +0, register aperture 1 at +0x2000. `CONFIG_REG_APER_SIZE` (0x110) reads 0x2000 and `CONFIG_REG_1_BASE` (0x10C) reads BAR2 + 0x2000 **[M][H]** |
| ROM | 128 KiB (`BIOS_ROM` bits 31:17) **[M][H]** | x86 VGA BIOS on PC boards. Open Firmware FCode with the Mac OS ndrv on Mac boards |

> **BAR2 history.** The emulation once decoded BAR2 as 32 KiB, a 16 KiB
> register file repeated, because the Mac OS 9 driver on a Beige G3 wrote the
> PIO FIFO to BAR2+0x5000 and host data to BAR2+0x57C0. That emulation also
> returned 0x4000 for `CONFIG_REG_APER_SIZE`. With the layout above, measured
> on a real card, the same driver boots to the desktop and runs Unreal. So it
> most likely finds register aperture 1 from `CONFIG_REG_APER_SIZE` (BAR2 +
> size + 0x1000 for the FIFO) **[A]**; the 0x4000 offset was the emulation's
> own value coming back.

## Register map regions **[M]**

| Range | Contents |
|-------|----------|
| 0x0000–0x00FF | Non-GUI registers, also in I/O space (BAR1) |
| 0x0100–0x0EFF | Non-GUI registers, MMIO only |
| 0x0F00–0x0FFF | PCI config image, read-only **[M][H]** |
| 0x1000–0x13FF | CCE (the PIO FIFO window starts at 0x1000). "CCE FIFO direct access" in the guide **[S]** |
| 0x1400–0x1FFF | GUI registers: FIFOed, **dword access only** |

Display and config registers allow 8, 16 and 32-bit access **[M]**. One Mac
OS 9 ndrv does an **unaligned** 32-bit read to save and restore one byte of
CRTC_GEN_CNTL **[D]**. See [display.md](display.md).

In the emulation, MMIO 0x3B0–0x3DF also reaches the VGA I/O registers, as on
later ATI parts **[A]**.

### Indirect access

- `MM_INDEX` 0x00 / `MM_DATA` 0x04 **[M]**. With `MM_INDEX` bit 31 (MM_APER)
  clear, MM_DATA reaches the register at that offset. With it set, MM_DATA
  reaches linear aperture 0 at that offset **[M][H]**. Accesses through MM_DATA
  **are** translated by the SURFACE windows (below), like linear aperture
  accesses **[H]**.
  - With bit 31 clear, only the low 13 bits pick the register: the index
    wraps at the 8 KiB register file, so 0x2F00, 0x4F00 and 0x0010_0F00 all
    reach 0x0F00, and 0x000F_0000 reaches MM_INDEX itself and reads back its
    value **[H]**. What MM_DATA does when the index points at MM_DATA is
    unknown.
  - With bit 31 set, MM_DATA **reads** go through aperture 0's byte swapper,
    but **writes** land unswapped (seen with APER_0_ENDIAN = 2, on two runs)
    **[H]**.
- `CLOCK_CNTL_INDEX` 0x08 / `CLOCK_CNTL_DATA` 0x0C: PLL registers, byte-wide.
  The index is in bits 4:0, PLL_WR_EN is bit 7, and PPLL_DIV_SEL is bits 9:8
  **[M]**. Later parts have PLLs above 0x1F (P2PLL at 0x2A–0x2C) **[D]**, so
  the emulation decodes 6 index bits. CLOCK_CNTL_DATA is a window onto the
  selected PLL register: a byte write changes only that byte of it **[H]**. The
  Mac Open Firmware driver relies on this, writing PLL registers a byte at a
  time and reading them back **[D]**.

## Byte order: CONFIG_CNTL (0xE0) **[M]**

| Bits | Field |
|------|-------|
| 1:0 | APER_0_ENDIAN: 0 none, 1 16 bpp swap (bytes swapped within each 16-bit half), 2 32 bpp swap (full dword reversal) **[M][H]**. 3: see below **[H]** |
| 3:2 | APER_1_ENDIAN, same encoding |
| 4 | APER_REG_ENDIAN: 32-bit swap of **every** register access, through both register apertures in BAR2 and through BAR1 **[H]** (the manual implies one aperture) |
| 8 | CFG_VGA_RAM_EN |
| 9 | CFG_VGA_IO_DIS |
| 19:16 | CFG_ATI_REV_ID (chip revision). **2 on the Apple card**, whose PCI revision is 0 **[H]** |

Details measured on a real card **[H]**:

- APER_REG_ENDIAN swaps 32-bit lanes for byte and halfword accesses too: a
  byte read of 0x0F00 returns the swapped dword's lane 0. MM_INDEX written
  through a swapped path is stored swapped, so it has to be written
  pre-swapped. Restoring CONFIG_CNTL while the bit is set needs the same care:
  written plain, the value arrives swapped, clearing bit 4 but possibly
  setting others.
- Linear aperture endian **mode 3** turns on both swappers at once and ORs
  their outputs: byte lane *d* gets source byte *d* ^ 1 **or** byte 3 − *d*. This
  holds for reads, for writes and for the byte enables of partial writes (a
  byte written to lane 0 lands in lanes 1 and 3). Partial writes also OR in
  whatever is on the bus lanes outside the access: usually zero, not always.
  Nothing is known to use mode 3.
- The Mac Open Firmware driver never writes CONFIG_CNTL **[D]**, so Mac boot
  code doesn't depend on any of this.

The two linear apertures exist **for PowerMac** **[M]**: a big-endian host
gets one register aperture it can map cacheable and linear apertures with
separate swap settings. The guide **[S]** says the same, suggests the second
register aperture for big-endian access on a Mac (and for write-combining on
a PC), and asks for apertures on 32 MiB boundaries. VRAM itself is little-endian. All engine-side
structures (command buffers, vertex data, textures, GART tables, descriptors)
are little-endian.

`DP_DATATYPE` bit 29, HOST_BIG_ENDIAN_EN, swaps host data (see the 2D notes)
**[M]**.

## Other memory configuration

| Register | Notes |
|----------|-------|
| `CONFIG_MEMSIZE` 0xF8 | VRAM size in bytes, 1 MiB granularity, max 32 MiB **[M]**. The Mac Open Firmware driver writes 16 MiB here, and it reads back **[D][H]** |
| `CONFIG_MEMSIZE_EMBEDDED` 0x114 | Reads 0 in the emulation **[A]**. The guide says no Rage 128 has embedded memory; it was meant for a later part **[S]** |
| `MEM_CNTL` 0x140 | Memory type. 0x0800_0300 after a reset **[H]**. The Mac Open Firmware driver writes 0x6000_4300 **[D]** |
| `MEM_SDRAM_MODE_REG` 0x158 | 0x0030_0000 at power-on **[H]**. The Mac Open Firmware driver read-modify-writes it, setting bit 31 for about 32 ms to issue an SDRAM mode-register set, then clearing it; later it writes 0x0031_0031 and repeats the bit 31 pulse **[D]** |
| 0x144–0x154 | `EXT_MEM_CNTL` 0x144, `MEM_ADDR_CONFIG` 0x148, `MEM_INTF_CNTL` 0x14C, `MEM_STR_CNTL` 0x150, `MEM_INIT_LAT_TIMER` 0x154 (names from an early Linux `aty128.h`, **[D]**). The Mac Open Firmware driver's values are in [mac-drivers.md](mac-drivers.md) |
| `HW_DEBUG` 0x128, `HOST_PATH_CNTL` 0x130 | Names from the same header **[D]**. Open Firmware writes 0x0C and 0x7F |
| `AGP_BASE` 0x170, `AGP_CNTL` 0x174 | |
| `AGP_APER_OFFSET` 0x178 | AGP image within the card's address space. The manual gives 32 MiB **[M]**. The emulation treats it as an offset into the host's AGP aperture, with the card-side window fixed at 32 MiB **[A]** |
| `PCI_GART_PAGE` 0x17C | PCI scatter-gather table base (8192 dword entries). Bit 0 = disable the PCI GART **[M]**. The guide limits the PCI GART to 4 MiB on PCI cards **[S]**. See [cce-pm4.md](cce-pm4.md) |
| `BUS_CNTL` 0x30 | Bit 6 = BUS_MASTER_DIS **[D]** |

## Values after a reset **[H]**

Read from the Apple card with pcipoke `rage128_power.py`, runs 20261228-110908 (PCI reset) and -111407 (power off for a
while), before anything had been written to it. What isn't listed below 0x1000 was 0, held garbage or wasn't read.
From 0x400 up it was read once the clocks were running. The PLL registers are in [display.md](display.md).

| Register                     | Value                        | Notes                                 |
|------------------------------|------------------------------|---------------------------------------|
| BUS_CNTL 0x30                | 880F4F41                     | bus mastering off (bit 6)             |
| GEN_INT_STATUS 0x44          | 00080000                     | GUI_IDLE                              |
| CRTC_GEN_CNTL 0x50           | 04000000                     | CRTC_DISP_REQ_EN_B                    |
| CRTC_EXT_CNTL 0x54           | 00E00000                     |                                       |
| DAC_CNTL 0x58                | FF000000                     |                                       |
| GPIO_MONID 0x68              | 00000700                     | the pins, nothing connected           |
| CONFIG_CNTL 0xE0             | 00020000                     | chip revision 2                       |
| CONFIG_XSTRAP 0xE4           | 00002442                     |                                       |
| CONFIG_BONDS 0xE8            | 0000000E                     |                                       |
| HOST_PATH_CNTL 0x130         | 0000207F                     |                                       |
| MEM_CNTL 0x140               | 08000300                     |                                       |
| EXT_MEM_CNTL 0x144           | 0000D67F                     |                                       |
| MEM_INIT_LAT_TIMER 0x154     | 3FFFFFFF                     |                                       |
| MEM_SDRAM_MODE_REG 0x158     | 00300000                     |                                       |
| AGP_CNTL 0x174               | 00700000                     |                                       |
| AGP_APER_OFFSET 0x178        | 02000000                     | 32 MiB, as the manual says            |
| PCI_GART_PAGE 0x17C          | 00000001                     | PCI GART off                          |
| 0x180, 0x190, 0x1A4          | 00000102, 000507F0, 00C00700 |                                       |
| CRTC_GUI_TRIG_VLINE 0x218    | 80000000                     | in range: the raster stands at line 0 |
| OV0_SCALE_CNTL 0x420         | 80FF0000                     | in reset                              |
| 0x428, 0x42C                 | 00000001                     | vertical accumulator starts           |
| 0x430, 0x434                 | 00000FFF, 000007FF           |                                       |
| 0x488, 0x48C                 | 20000000                     | horizontal accumulator starts         |
| 0x4F8                        | 00000010                     |                                       |
| PM4_STAT 0x7B8               | 000000C0                     | 192 free entries                      |
| 0x7D0                        | 00000007                     |                                       |
| BM_QUEUE_STATUS 0xA10, 0xA14 | 00802222                     |                                       |
| BM_CHUNK_0_VAL 0xA18         | 000000FF                     |                                       |
| 0xA1C                        | 0F0F0F0F                     |                                       |
| SURFACE_DELAY 0xB00          | 00000131                     |                                       |
| GUI_STAT 0x1740              | 00000040                     | idle                                  |
| 0x1744                       | 00000102                     |                                       |
| TRI_LIN_CNTL 0x1804          | 000000F0                     |                                       |

**A PCI reset doesn't touch most of the 2D and 3D state.** These keep what they held, and hold garbage after power-on:
the brush (0x1470–0x157C), the colour compare, source and brush colours, scratch registers, Bresenham registers,
scissors, DP_DATATYPE, DP_MIX, the write mask, DEFAULT_SC_BOTTOM_RIGHT, Z_STEN_CNTL_C and STEN_REF_MASK_C. The CCE's
microcode and the fog table do too.

These are cleared to 0: DST_OFFSET, DST_PITCH, SRC_OFFSET, SRC_PITCH, DEFAULT_OFFSET, DEFAULT_PITCH, DP_CNTL,
SRC_SC_BOTTOM and nearly all of the 3D context (0x1CA0–0x1D3C), and below 0x1000 everything tried: BIOS scratch
registers, AGP_BASE, cursor colours, overlay keys, PM4_BUFFER_OFFSET, surfaces.
BIOS_4–7_SCRATCH (0x20–0x2C) don't exist: they read 0 whatever is written.

## The card's own address space

Engine addresses (texture offsets, Z offset, vertex buffers, ring, indirect
buffers) are 26-bit card addresses:

- **0 – 32 MiB:** local VRAM (mirrored if smaller).
- **32 MiB – 64 MiB:** the AGP / PCI GART window. Linux (`R128_AGP_OFFSET`) and
  Mac OS X both put GART memory at card address 0x0200_0000 **[D]**, and the
  guide describes the same split **[S]**.

Texture offsets use bits 25:0 for the address and bits 31:30 to choose a tiled
layout **[8]**.

## Surfaces and tiling

### SURFACE windows (0x0B00–0x0B3C) **[M][H]**

The manual confirms these as Rage 128 registers. Mac OS 9 programs them;
nothing else seen does **[D]**.

| Register | Notes |
|----------|-------|
| `SURFACE_DELAY` 0xB00 | POW2 (3:0), NONPOW2 (7:4), SURF_TRANSLATION_DIS (bit 8) **[M]**. Bits 8:0 read back (higher bits not tried) **[H]**. 0x131 on the rig after its init **[H]** (manual defaults 3, 5, 1) |
| `SURFACEn_LOWER_BOUND` 0xB04 + 0x10·n | Keeps bits 25:6 (64-byte granular) **[H]**. Inclusive |
| `SURFACEn_UPPER_BOUND` 0xB08 + 0x10·n | Keeps bits 25:6 **[H]**. **Exclusive** **[H]** |
| `SURFACEn_INFO` 0xB0C + 0x10·n | SURFn_PITCHSEL, bits 4:0; nothing else reads back **[H]** |

There are 4 surfaces (n = 0–3).

PITCHSEL (bytes per line): 0 = linear (window off), 1–7 = 64, 128 … 4096,
8 = 640, 9 = 1280, 10 = 2560, 11 = 5120, 12 = 1600, 13 = 3200, 14 = 6400,
15 = 832, 16 = 1664, 17 = 3328, 18 = 1920, 19 = 3840 **[M]** (every code
checked on the card **[H]**).

A host access, through a linear aperture or through MM_DATA, whose address
falls in [LOWER, UPPER) of a window with PITCHSEL ≠ 0 sees the tiled surface
that starts at LOWER as if it were linear at the window's pitch **[H]**. The
layout is the one below, with LOWER as the base, and matches what the 2D
engine draws: a surface the engine tiles reads back linear through a window
**[H]**. **SURF_TRANSLATION_DIS set turns every window off** **[H]**; with
the rig's 0x131 nothing is translated until software clears it.

### Tile layout **[H]**

Measured with pcipoke (rage128_2d_tile.py, runs 20261214-131454 to -133436;
rage128_2d_24bpp.py, run 20261214-135237) through the windows and the 2D
engine at 8, 16, 24 and 32 bpp (at 24 bpp `reg` counts 8-byte units). One rule fits
every case. 86Box's formula **[8]** (which notes that ATI's guide misprints
its third term), and MAME's after it, get the plain layout right and miss
the swap.

Tiles are 64 bytes × 16 lines (1 KiB). Let `P` be the surface's byte pitch
(after the 2D engine's rounding down to 16 bytes, which only matters at
8 bpp), `reg` = `P / (8 · bytes per pixel)`, or `P / 8` at 24 bpp (the pitch
register, units of 8 pixels, 8 bytes at 24 bpp; for a window every pitch is
a multiple of 64, so bit 0 is clear), and `B` the base. Byte `xb` of line `y` is at `B + L`, possibly swapped:

```
S = 16 · (reg & ~1) · unit       // unit: 8 · bytes per pixel, 8 at 24 bpp
                                 // (S = 16·P unless reg is odd)
L = S·(y / 16) + 1024·(xb / 64) + 64·(y % 16) + (xb % 64)

if ((y / 16) + (reg & 1)) is odd:
    k    = min(trailing zeros of floor(P / 64), trailing zeros of B / 1024)
           (0 if B isn't a multiple of 1024; B = 0 counts as aligned)
    mask = k == 0 ? 0 : k < 3 ? 1 : 5
    address = (B + L) XOR (mask << 10)
else
    address = B + L
```

In words:

- For a pitch that is a multiple of 64 bytes the tiles go row by row, as
  the guide says, but **every other tile row has its tiles swapped**: in
  pairs (XOR 1 on the tile index) when the pitch in tiles and the base in
  KiB are both even, and also in halves of 8-tile groups (XOR 5) when both
  are multiples of 8. With an odd number of tiles per row, or a base on an
  odd KiB, nothing moves. It looks like a bank interleave on address bits
  10 and 12.
- The swap is an XOR on the **absolute** address, so it depends on the
  base: the same surface at 0x20000 and at 0x20400 is laid out differently.
- A pitch that isn't a multiple of 64 still tiles. Tile rows are 16 × the
  pitch apart with the register's bit 0 dropped, so at 32 bpp (bit 0 set
  for any such pitch) they are a whole number of KiB apart and the last,
  partial tile of a row overlaps the next row's first. At 8/16 bpp with
  bit 0 clear they are exactly 16 × the pitch apart and tiles straddle
  1 KiB boundaries. Bit 0 also flips which rows are swapped. The guide
  only allows multiples of 64 **[S]**.

Tiling is selected per surface:

- 2D: `DST_PITCH` / `SRC_PITCH` bit 16, which `DST_PITCH_OFFSET` /
  `SRC_PITCH_OFFSET` bit 31 loads and a GMC default load copies from
  `DEFAULT_PITCH` bit 16 **[H]** (see [2d-engine.md](2d-engine.md));
- `DST_PITCH_OFFSET_C` bit 31 (3D colour) **[M]**;
- `Z_PITCH_C` bit 16 (Z) **[M]**;
- texture offset bit 31 **[H]** (30 alone is another layout, see [3d-engine.md](3d-engine.md));
- `CRTC_OFFSET_CNTL` TILE_EN (scanout, not emulated).

**3D uses the same layout** for Z buffers (16-bit, pitches of 1024 and 1280 bytes)
and textures (8, 16 and 32 bpp, 64 to 1024 bytes wide, on 1 KiB boundaries and off them) **[H]**.
Colour buffers and scanout aren't checked. The emulation does the same everywhere, for pitches
that are multiples of 64.

## VGA

There is a standard VGA core. The palette, DAC mask and 8-bit DAC mode are
shared with the native CRTC (see [display.md](display.md)).

`MEM_VGA_WP_SEL` 0x38 / `MEM_VGA_RP_SEL` 0x3C bank the 64 KiB VGA window. The
emulation treats each as two 32 KiB page numbers: low 16 bits for the lower
half of the window, high 16 bits for the upper half. This applies only in
packed-pixel (chain-4) modes, as on mach64 **[A]**.

A VGA-class card decodes A0000–BFFFF and 3B0–3DF whenever the PCI memory / I/O
decoders are on.
