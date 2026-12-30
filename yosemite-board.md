# The Yosemite board (Power Mac G3 Blue & White / G4 "Yikes!")

Notes on the machine side, limited to what matters for the graphics card and
for getting the machine to boot in an emulator.

## Overview

The G3 B&W (PowerMac1,1, codename "Yosemite") is essentially the tower version of the iMac G3,
complete with much of the same chipset and a friendly candy-colored plastic case.
Unlike the iMac and beige G3s, there is no integrated graphics card;
it is instead moved to a dedicated PCI slot, and by default is an ATI Rage 128.

The G4 Yikes! (PowerMac1,2) machines were part of Apple's mad dash to get the G4 machines
to market and were Yosemite boards with a G4 processor card, but without an ADB port.
Further headaches arose when Apple could not deliver on their promised CPU speeds
that customers had pre-ordered. Both the Yikes! and Yosemite machines were discontinued by the
end of 1999, and the Sawtooth machines eventually shipped with their promised clock rates.

These machines were overall the last of the Gossamer machines, with the Sawtooth
heralding the arrival of the Core99 platform, based around the fancy new UniNorth
northbridge. The last supported OS is Mac OS X 10.4 Tiger; 10.5 Leopard will not boot
even on the Yikes as Leopard dropped Gossamer platform support entirely.

## PCI layout

From an ioreg dump of a PowerMac1,2:

| Bus | Dev.fn | Device                       | IDs             | IRQ |
|-----|--------|------------------------------|-----------------|-----|
| 0   | 00.0   | MPC106 "Grackle" northbridge | 1057:0002       |     |
| 0   | 0D.0   | DEC 21154 PCI-PCI bridge     | 1011:0026 rev 2 |     |
| 0   | 10.0   | PCI slot J12 @ 66 MHz        | varies          | 22  |
| 1   | 00.0   | TI PCILynx FireWire          | 104C:8000       | 21  |
| 1   | 01.0   | CMD646 UltraDMA IDE          | 1095:0646 rev 7 | 26  |
| 1   | 02.0   | PCI-X Slot J11               | varies          | 23  |
| 1   | 03.0   | PCI-X Slot J10               | varies          | 24  |
| 1   | 04.0   | PCI-X Slot J9                | varies          | 25  |
| 1   | 05.0   | Apple 343S1211 "Paddington"  | 106B:0017       |     |
| 1   | 06.0   | OPTi 82C861 USB              | 1045:C861 rev 10| 28  |

The IRQ numbers are Paddington interrupt inputs. Each slot has **one**
interrupt line shared by INTA#–INTD#. A card that drives more than one pin
needs a wired-OR.

## Graphics card notes

The Yosemite and Yikes machines shipped with an ATI Rage 128 GL PCI card.

- **The boot ROM has no Rage 128 driver.** The card's FCode ROM (113-57407-204)
  builds the display node and supplies the Mac OS ndrv.
  - A PC graphics card has no FCode, so Open Firmware won't drive it. Only Mac
    editions of cards are useful in J12.
  - Some MAME PC PCI card models also assume x86 system details.
- 3dfx shipped Mac editions of the Voodoo3 with FCode. They're possible future
  options for J12.
- The Rage 128 also works in a Beige G3 PCI slot under Mac OS 9 (from hard
  disk). That's how the BAR2 question in the PCI notes came up.

## Emulation pitfalls found while bringing the board up

- **Boot ROM:** only the Yikes! ROM (1.2f2, built 1999-08-19,
  `powermac12_1.2f2.bin`, CRC32 `35be26bf`) is dumped so far.
  - It reports the machine as PowerMac1,2, so Mac OS believes it's a Yikes!.
  - Watch for G4-only SPR accesses when running it on a 750.
  - A genuine PowerMac1,1 ROM is still wanted.
- **Cuda handshake timing:** Cuda and the PPC poll each other's VIA handshake
  lines (TREQ, BYTEACK, TIP, shift register clock/data).
  - Without tight interleaving the firmware black-screens.
  - Several MAME Mac drivers need this; pmac6200 shows Sad Macs without it.
  - Running at perfect quantum all the time costs most of the recompiler's
    speed. The working approach: boost to the finest quantum for ~10 ms after
    every handshake edge or poll, and abort the CPU's timeslice on PPC-side
    handshake changes. This reaches the desktop faster than perfect quantum
    throughout.
- **CMD646:** the generic PCI IDE model can't stand in for it. It needs its own
  device, and the B&W firmware needs programming interface **0x8F** (native
  mode) to read it at all. Its bus-master DMA goes through Grackle's PCI memory
  space, where system RAM is mapped.
- **The OPTi USB controller must be present.** Without it, Mac OS 9 crashes
  on the gray crosshatch screen, as a result of the Macintosh Toolbox trying
  to load the driver but locking up on a null pointer dereference.
- **ADB** keyboard and mouse must be the default input devices.
- The generic PCI bridge model reads the 21154's secondary status as 0xFFFF.
  It doesn't implement the DEC-specific config registers at 0x40–0xFF.
- The Mac OS 9 CMD646 driver polls the IDE drive's status register and expects
  that the IDX bit will toggle. If it doesn't, then the boot will stall until the
  driver reaches its timeout state.
- DIMM sizing: the iMac ROM probes each module through two Grackle banks. It
  hasn't been checked whether this ROM does the same.
- The emulated driver currently uses Cuda firmware 341S0060. The Yikes! board
  has a 341S0262 (3.02). This needs reconciling.
