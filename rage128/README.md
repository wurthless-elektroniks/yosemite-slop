# ATI Rage 128 — emulation reference notes

These were split from README.md because of notes and tools dumped to atirage/.

Claude analyzed the following to generate this:

- ATI's RAGE 128 VR/GL Register Reference Manual (RRG-G04100-C)
- ATI's RAGE 128 PRO Register Reference Guide (RRG-G04500-C), for the colour
  compare and datapath registers
- ATI's RAGE 128 Software Development Guide (SDK-G04000), for the CCE packet
  formats, CCE start-up and the 3D state values
- 86Box's Rage 128 emulation
- The X.Org r128, Linux aty128fb, Linux r128 DRM and Mesa r128 drivers
- ATI's "Rage 128 driver 1.02" CD for Windows 9x/NT4/2000/XP, including
  the register name table in its OpenGL driver
- ATI's NT4 (4.3.3261) and XP (6.13.10.5004) Rage 128 drivers, checked for
  trapezoid register use
- ATI's XP driver 6.13.3279, for its CCE microcode
- Mac OS 9 drivers: the card ROM ndrv, ATI Driver Update, ATI Graphics
  Accelerator and the ATI Rage 128 3D Accelerator RAVE engine
- Mac OS X 10.4 ATIRage128 drivers (1.4.4): kext, GL, 2D and DVD
- Firmware dumps, an ioreg dump and Open Firmware output from my G4 Yikes
  and its OEM Rage 128 GL Mac edition video card
- Side-by-side comparisons with real hardware (Unreal and Nanosaur under
  Mac OS 9 RAVE)
- Register probes of a real Apple OEM Rage 128 GL PCI card in an x86 test rig
  (pcipoke), including a replay of its Open Firmware setup captured in MAME,
  2D engine drawing on it read back from VRAM (fills, brushes, blits and
  host data), the CCE in PIO mode (packets, waits and flips) and with bus
  mastering, and whole pictures captured from games in MAME, drawn and timed

## Introduction

These are notes on the ATI Rage 128 (R128) family, mainly the Apple OEM
Rage 128 GL that shipped in the Power Mac G3 (Blue & White) and the Power Mac
G4 (PCI Graphics, "Yikes!"). They come from writing a MAME device for the chip.

They are meant as a hardware reference that can be read **without** the MAME
source. That code was largely machine-generated and is not a good model to copy.
Where the notes describe what that emulation does, they say so. Everything else
is a statement about the hardware, tagged with how much we trust it.

## Source tags

Every non-obvious fact carries one or more of these tags:

| Tag | Meaning |
|-----|---------|
| **[M]** | ATI *RAGE 128 VR/GL Register Reference Manual*, P/N RRG-G04100-C rev 0.02, Jan 1999 (eng. doc rev 2.238, 300 pp). Official, but it covers config/PLL/pixel cache, PCI/AGP, VGA, CRTC/DAC/memory controller, the 2D engine and misc. **The 3D/scaler, CCE and video/DVD chapters are missing.** So it has no PM4 packet formats, no CCE (0x1000–0x13FF) registers and few 3D registers. |
| **[P]** | ATI *RAGE 128 PRO Register Reference Guide*, P/N RRG-G04500-C rev 1.01, Jan 2000 (on bitsavers). Official, but written for the Rage 128 Pro, so check it against [M] where both cover a register. Its bus mastering section is empty. |
| **[S]** | ATI *RAGE 128 Software Development Guide*, P/N SDK-G04000 rev 0.01, Aug 1999 (372 pp, a first draft). Official. It has what the register manual lacks: the CCE packet formats (its appendix F), microcode loading, ring and indirect buffers, the PCI GART, PIO line drawing, and the names and values of the 3D state fields. It gives almost no register addresses or bit positions outside the packets, and it contradicts itself in places. |
| **[D]** | Seen in a shipping driver: disassembly of ATI's Mac OS 9 / Mac OS X / Windows drivers, or the X.Org r128, Linux aty128fb and r128 DRM sources. "Drivers do this" does not mean "hardware requires this". |
| **[8]** | Taken from 86Box's Rage 128 implementation (`vid_ati_rage128*.c`), which was checked against games on real cards. |
| **[H]** | Checked on a real card: rendering compared side by side on real hardware, or registers and VRAM probed directly on an Apple OEM Rage 128 GL PCI card in a test rig. |
| **[A]** | Assumption made so the drivers work in emulation. Plausible, unverified. Treat as a hypothesis. |

Where two sources disagree, both are given and the disagreement is listed in
[open-questions.md](open-questions.md).

**The card has the final say.** ATI's documents ([M], [P], [S]) are sources
like any other, not the authority. Where one of them disagrees with a
measurement on a real card **[H]**, the card is right and the document is
noted as wrong for this chip. Where a document disagrees with the drivers or
the emulation and nothing has been measured, the question stays open until a
test on the card settles it.

## Files

| File | Contents |
|------|----------|
| [pci-and-apertures.md](pci-and-apertures.md) | Variants and IDs, PCI config and capabilities, BARs, register map regions, linear/register apertures, endian swappers, MM_INDEX, SURFACE windows and the tile layout, VGA banking |
| [display.md](display.md) | CRTC timing, pixel formats, flips, PLL, DAC/palette, hardware cursor, overlay scaler, interrupts, DDC / GPIO_MONID / I2C engine |
| [2d-engine.md](2d-engine.md) | How it differs from the mach64, GUI master control, datatypes, brushes, ROP3, scissors, colour compare, rectangles, blits, host data, Bresenham lines, the scaler registers, GUI DMA |
| [cce-pm4.md](cce-pm4.md) | The CCE command processor: modes, FIFO, ring and indirect buffers, bus mastering through AGP / PCI GART, packet types 0–3, every Type 3 opcode seen and its payload |
| [3d-engine.md](3d-engine.md) | 3D context registers, vertex formats, primitive walking, setup (shading, culling, perspective), texture units, formats and mip layout, filtering, combiners, fog, alpha test, Z/stencil, blending, keys, stipple |
| [mac-drivers.md](mac-drivers.md) | How Mac OS 9 (ROM ndrv, ATI Graphics Accelerator, RAVE engine) and Mac OS X 10.4 drive the card, and the Apple OEM option ROM |
| [open-questions.md](open-questions.md) | Contradictions between sources, unverified assumptions, and a list of tests to run on a real card |

## The chip in one paragraph

The Rage 128 drops the mach64/Rage Pro register layout for a new one, which the
original Radeon later inherited. So Radeon documentation and drivers are often
a useful second opinion, but check before trusting them. It has:

- a standard VGA core;
- a native CRTC with a 64×64 cursor and an overlay scaler;
- a 2D "GUI" engine driven by memory-mapped registers;
- a setup engine and pixel pipeline for 3D with two texture units;
- the **CCE** (Concurrent Command Engine), a microcoded command processor
  that reads "PM4" packets. It takes them from a PIO FIFO or by bus-mastering
  ring and indirect buffers from system memory through AGP or a PCI GART.

All 3D drawing goes through the CCE. In practice so does most accelerated 2D
on Mac OS. Registers in the 0x1400–0x1FFF "GUI" range are FIFOed and
dword-only **[M]**.

## Chip family codes

ATI's own drivers use internal family numbers that don't appear in the PCI IDs.
The Mac OS 9 RAVE engine gets them from the resource manager
(`ARM_GetVRAMInfo`, field 52). It has seen 0x500, 0x510, 0x512, 0x520,
0x550, 0x560 and 0x570, and refuses to run on anything below 0x500 **[D]**.
Which family is which product isn't confirmed. Several driver workarounds key
off these codes (see [mac-drivers.md](mac-drivers.md)).

## Provenance

The source for these notes:

- the `yosemite-slop` branch of `wurthless-elektroniks/mame`
  (`src/devices/video/rage128*.cpp`, `src/devices/bus/pci/rage128_pci.cpp`,
  `src/mame/apple/macyosemite.cpp`);
- notes kept while disassembling the Mac OS 9 "ATI Rage 128 3D Accelerator"
  RAVE extension (PEF, built 2002-09-03);
- the register manual and the software development guide cited above;
- testing Unreal (RAVE) and Nanosaur under Mac OS 9, and Chess (OpenGL) under
  Mac OS X, against a real card;
- register-level probes of a real Apple OEM Rage 128 GL PCI card (1002:5245
  rev 00) in an x86 test rig: PCI resources, config mirror, apertures and
  swappers, MM_INDEX/MM_DATA, PLL and memory controller power-on values. The
  card was brought up by replaying the Open Firmware setup as captured in
  MAME (see [mac-drivers.md](mac-drivers.md));
- 2D engine probes on the same card through direct register writes: register
  readback, fills, ROPs, scissors, write mask, colour compare, brushes,
  blits and host data. Each run was recorded and replayed in MAME to compare
  the two access by access;
- CCE probes on the same card in PIO mode, with the microcode from Mac OS X and from
  Windows XP: the microcode store, FIFO modes, 2D packets, WAIT_UNTIL and page flips;
- the first 3D probes on the same card: single triangles with inline vertices.

The emulation boots Mac OS 9 to the desktop with 2D and RAVE 3D acceleration,
on both the B&W G3 driver and MAME's Beige G3 (through a PCI slot patch). It
also handles a lot of behaviour seen from the Mac OS X 10.4 ATIRage128 kext,
GL, 2D and DVD drivers (1.4.4). Mac OS X boots to the desktop with 2D
acceleration, and Chess's OpenGL board renders the same as on a real card.
Most Mac OS X notes are still marked [D], since how well OS X runs wasn't the
main focus.
