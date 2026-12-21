# RAGE IIC cold-boot sequence from the iMac G3 boot ROM

Where the trayloading iMac G3's onboard RAGE IIC gets set up from power-on, read out of the 1 MB boot ROM
(`imacboot.u3`). Written as a starting point for bringing up a Rage II+DVD in pcipoke. The II+DVD (1002:4755)
and the IIC (1002:4756/4757/4759) are both mach64 GT-B parts; the ROM calls its chip `ATY,GT-Bc`.

Tags: **[F]** read from the FCode (static, exact); **[N]** register name recalled from atyfb / Xorg `atiregs.h`,
not checked against a document; **[?]** guess.

## Where it is in the ROM

- The Open Firmware image starts at 0x8000 (a copy is at 0x80000). Its header has (offset, length) pairs at
  +0x20, +0x28, +0x38 and +0x48; offset bit 0 set means LZSS-compressed, starting at `offset & ~0x1F`.
- The ROM's decompressor (0x82F4) is plain Okumura LZSS: 4 KB window cleared to zero, start position 0xFEE,
  flag bits LSB first (1 = literal), match = 12-bit window position + 4-bit length + 3. Each part is a separate
  stream. (Strings in the raw ROM look almost right, but decoding from any point other than the stream start
  corrupts some back-references.)
- The main part (ROM 0xCDC0, 243,579 bytes → 415,392 bytes) holds two complete ATI option ROMs as FCode:
  - 0x452F8, 0x2C41 bytes: `ATY,RageIIC_C`, model `ATY,GT-Bc`, `ATY,Rom#` "XXX-XXXXX-103", `ATY,Fcode` "1.63"
  - 0x55080, 0x2D31 bytes: `ATY,RagePro_C`, model `ATY,GT-C` (the later tray-loaders); same structure
  - each is followed by its Mac OS driver (`driver,AAPL,MacOS,PowerPC`, PEF, "iMAC 1.0f8" for the IIC), stored
    as 32-byte FCode string chunks: 45,051 bytes (IIC) and 46,709 bytes (Pro). There is a third, unrelated PEF
    at 0x3CA5A.
- There's no separate video ROM: the FCode is the onboard chip's option ROM, run by Open Firmware like a
  card's ROM would be.

`imac-rom-tools/newworld_bootrom.py imacboot.u3 outdir --fcode` reproduces all of this.
`imac-rom-tools/detok.py` is a small FCode detokenizer. The extracted parts, both detokenized listings
and the two PEF drivers are ATI/Apple code, so they are not in the repository.

## How the FCode reaches the registers [F]

All register access goes through `base + offset` with little-endian `rl!`/`rw!`/`rb!`, so the values below are
the registers' logical values. The offsets are the usual block-0 byte offsets.

- **At probe time it uses I/O space, not memory.** It writes the inverse of config word 0x16 (the upper half
  of BAR1) and reads it back to see whether BAR1 is relocatable:
  - relocatable: map BAR1 (I/O, 0x100 bytes), registers at offset 0;
    config byte 0x40 = (old & 0xFC) | 0x0C; set command bit 0 (I/O enable)
  - not relocatable: map fixed I/O 0x0000–0xFFFF, registers at 0x2EC + offset;
    config byte 0x40 = (old & 0xF8) | 0x08; set command bit 0
  - what config 0x40 bits 3:2 do: [?] (probably block-I/O decode enable)
- **At install (first open)** it maps BAR0 (16 MB from the BAR at config 0x10), puts the registers at aperture
  + 0x7FFC00, and sets command bit 1 (memory enable).

## Probe-time sequence, in order [F]

1. Calibrate a delay loop (no chip access).
2. Choose the register path as above.
3. Core registers. Each `rl!` here is read back. A mismatch sets a bit in the `ATY,Status` property, but the
   sequence carries on anyway.

   | Offset | Name [N]        | Width | Value         | Status bit if readback differs |
   |--------|-----------------|-------|---------------|--------------------------------|
   | 0x0A0  | BUS_CNTL        | 32    | 0x6B33A040    | 0x200                          |
   | 0x018  | CRTC_INT_CNTL   | 16    | 0x0000        | —                              |
   | 0x01C  | CRTC_GEN_CNTL   | 32    | 0x01000240    | 0x100                          |
   | 0x0D0  | GEN_TEST_CNTL   | 32    | 0x00000000    | 0x080                          |
   | 0x0AC  | EXT_MEM_CNTL    | 32    | see table     | 0x040                          |
   | 0x034  | MEM_ADDR_CONFIG | 32    | 0 (all types) | 0x040                          |
   | 0x0B0  | MEM_CNTL        | 32    | see table     | 0x040                          |
   | 0x0E4  | CONFIG_STAT0    | 16    | see table     | 0x400                          |
   | 0x0C4  | DAC_CNTL        | 32    | 0x80010102    | — (not read back)              |

   Per memory type. The iMac's FCode hard-codes type 5; it never reads straps. Type 5 is right for the
   board: the Columbus EVT schematic shows SGRAM-256KX32 parts.

   | Type (aty_gt_ram [N]) | CONFIG_STAT0 low 16 | MEM_CNTL   | EXT_MEM_CNTL |
   |-----------------------|---------------------|------------|--------------|
   | 5 SGRAM (iMac)        | 0x001D              | 0x006211B3 | 0xA5004C01   |
   | 4 SDRAM               | 0x001C              | 0x006211B3 | 0xA5004C01   |
   | 3 HPDRAM              | 0x001B              | 0x00331593 | 0            |
   | 2 EDO                 | 0x001A              | 0x00331593 | 0            |
   | other                 | 0x0019              | 0x00331593 | 0            |

   The FCode also defines MEM_CNTL 0x003376D3, EXT_MEM_CNTL 0x75130601 and CONFIG_STAT0 0x1E, but this
   sequence never uses them.

4. Clocks. CLOCK_CNTL (0x90) byte 0 ← 0. Then each PLL register is written as byte 0x91 ← (index << 2) | 2,
   followed by byte 0x92 ← data. Order and values:

   | #  | PLL index | Name [N]      | Value |
   |----|-----------|---------------|-------|
   | 1  | 0x00      | MPLL_CNTL     | 0xCD  |
   | 2  | 0x01      | VPLL_CNTL     | 0xD5  |
   | 3  | 0x16      | SPLL_CNTL1    | 0xCC  |
   | 4  | 0x07      | VCLK0_FB_DIV  | 0xDA  |
   | 5  | 0x06      | VCLK_POST_DIV | 0x03  |
   | 6  | 0x02      | PLL_REF_DIV   | 0x1F  |
   | 7  | 0x05      | PLL_VCLK_CNTL | 0x03  |
   | 8  | 0x04      | MCLK_FB_DIV   | 0xB5  |
   | 9  | 0x15      | SCLK_FB_DIV   | 0xA4  |
   | 10 | 0x0B      | PLL_EXT_CNTL  | 0x01  |
   | 11 | 0x17      | SPLL_CNTL2    | 0x10  |
   | 12 | 0x03      | PLL_GEN_CNTL  | 0x64  |

   On the RAGE II+DVD the PLL index wraps at 16, so 0x15–0x17 land on PLL 5–7 there. The PCI RAGE IIC has
   registers of its own there, a second PLL called SCLK ([rage2c-pci-hardware.md](rage2c-pci-hardware.md), "Clocks").

   Then it waits 6 ms. The FCode computes MCLK as 2 × 14.318 MHz × MCLK_FB_DIV / PLL_REF_DIV / 2^(PLL_EXT_CNTL
   & 7) = 2 × 14.318 × 181 / 31 / 2 ≈ **83.6 MHz**. So the reference is assumed to be 14.31818 MHz, and bits
   2:0 of PLL 0x0B are the MCLK post divider. By ATI's later register guides that is the memory's clock (XCLK):
   PLL_GEN_CNTL 0x64 (6:4 = 6) runs the engine from SCLK instead, 2 × 14.318 × 164 / 31 / 2 ≈ **75.7 MHz**
   (calculated; on the PCI card the same reading of its registers was confirmed by timing the engine).
5. DLL (PLL 0x0C, DLL_CNTL [N]). For SDRAM/SGRAM (type & 4): 0xA6, 0xE6, wait 6 ms, 0xA6, wait 6 ms. Other
   types: 0xE2, then 0xA0.
6. SDRAM/SGRAM mode setup on EXT_MEM_CNTL byte 0 (0xAC), only when type & 4. With v = the current byte:
   write v|0x02, v|0x0A, v|0x0E; wait 1 ms; write (v&0xF3)|0x02, then v&0xF1; wait 6 ms.
7. Byte 0xE2 ← 0x0F. That's byte 2 of CONFIG_CHIP_ID [N]; why it's written is unknown [?].
8. The rest is display work: a CRTC mode via `set-mode`'s helpers (CRTC 0x00–0x0C, 0x14, overscan 0x40–0x48,
   DSP_CONFIG 0x20 / DSP_ON_OFF 0x24, VCLK0 on PLL 7/6/0x0B), DDC/EDID through GP_IO bytes 0x79–0x7B, and
   monitor sense (0x40 ← 0x60606000, wait 80 ms, check DAC_CNTL bit 7). Then I/O decode is turned off again.
   pcipoke needs none of this.

## Install time (first open) [F]

- Map the aperture and enable memory decode, as above.
- Memory sizing, tried at 8, 6, 4, then 2 MB. For each size:
  - MEM_CNTL = (MEM_CNTL & 0xF0) | code, where code is 8 MB → 0xB, 6 → 9, 4 → 7, 2 → 3, anything else → 1
  - for type 5 only: set bit 29 of EXT_MEM_CNTL (byte 0xAF bit 5), rerun step 6 and test; if that fails, clear
    the bit, rerun step 6 and test again
  - test: write 16 bytes (each the low byte of its own address) at aperture + size − 0x1317B; write 0x80 to byte
    0x2E (MEM_BUF_CNTL byte 2 [N], probably a flush [?]); read them back; repeat with the bytes inverted
  - the largest size that passes is kept, otherwise 0
- Palette through DAC_REGS 0xC0–0xC3 (0xC2 mask ← 0xFF), then `set-mode`.

## What the FCode leaves out

**It never enables the drawing engine.** GEN_TEST_CNTL is written as 0, and nothing touches the GUI registers;
the Open Firmware console draws with the CPU through the aperture. Engine enable and the engine's default state
(the setup the RAVE extension, and so the macrun streams, take for granted) must come from the Mac OS driver,
which sets a `needFullInit` property. Two ways to get it:

- capture in MAME `imacg3` from power-on to the Finder, as was done for the Rage 128 in `macyosemite`
  (MAME's register reads, such as memory sizing and PLL lock, must look like the real chip's)
- run the extracted IIC PEF driver in macrun's PPC interpreter and log its init path

## For the Rage II+DVD in pcipoke

- The register layout and init structure carry over: same GT-B family, same I/O BAR1 access path.
- **Board-specific values don't carry over safely:** memory type, MEM_CNTL / EXT_MEM_CNTL timings and MCLK
  (83.6 MHz suits the iMac's SGRAM). A PC card straps its memory type into CONFIG_STAT0, and its x86 BIOS has
  its own clock and memory tables.
- Suggested order when the card arrives (all reads first, like the Rage 128 rule of "nothing above 0x1000
  until it's initialised"):
  1. read config space, BAR1 and the expansion ROM;
  2. through I/O BAR1, read CONFIG_CHIP_ID (0xE0), CONFIG_STAT0 (0xE4), MEM_CNTL (0xB0) and the PLL registers;
  3. find the PLL/memory tables in the card's own BIOS;
  4. only then write: this sequence with the card's memory type, timings and MCLK.
