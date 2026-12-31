# CCE (PM4) command processor

The CCE is a microcoded command processor. The driver loads its microcode,
then feeds it "PM4" packets, either:

- by **PIO**, writing dwords into a FIFO window in the register aperture; or
- by **bus mastering**, from a ring buffer, plus indirect buffers launched from
  it, in VRAM or in system memory through AGP or the PCI GART.

**None of this is in the register manual**, because its CCE chapter is
missing **[M]**. ATI's software development guide **[S]** documents the packet
formats, microcode loading and the ring and indirect buffers, but gives few
register addresses or bit positions. The rest comes from drivers (X.Org/Linux
r128 DRM, Mac OS 9 / Mac OS X, ATI's NT driver) and from what made them work
**[D]/[A]**. The PIO modes, the microcode store, starting the CCE and bus
mastering have been measured on a card **[H]**.

The microengine turns packets into register-and-data pairs that it pushes into
the same 64-entry command FIFO that PIO register writes use **[S]**. So a
packet does what its register writes would do; the microcode decides which
writes those are.

On Mac OS 9 **all** 3D, and nearly all accelerated 2D, goes through the CCE
via ATI's resource manager (`ATIResManager`, `ARM_*` calls, `ARMQSSubmitList`)
**[D]**. Command buffers there are:

- little-endian;
- at most 16384 dwords;
- padded to an even length with a Type 2 packet (0x80000000).

## Microcode

| Register | Notes |
|----------|-------|
| `PM4_MICROCODE_ADDR` 0x7D4 | Address (8 bits), for reads and writes **[H]** |
| `PM4_MICROCODE_RADDR` 0x7D8 | Write-only: sets the same address and fetches that word for reading **[H]** |
| `PM4_MICROCODE_DATAH` 0x7DC | High dword, 5 bits stored (4:0) **[H]** |
| `PM4_MICROCODE_DATAL` 0x7E0 | Low dword; reading or writing it advances the address **[H]** |

The store is 256 words of 2 dwords. To load it: wait for the engine to go
idle, write 0 to PM4_MICROCODE_ADDR, then write DATAH then DATAL for each
word.

On the card **[H]**:

- There is one address for reading and writing. RADDR itself always reads 0.
- A DATAH write is only held. A DATAL write stores the held high half with it and
  advances the address, whether or not DATAH was written since the last one. The
  guide says it only advances after a DATAH write **[S]**; that's wrong.
- Reads are fetched ahead: after a RADDR write, DATAL returns that word even if
  writes have moved the address since. Write RADDR before reading.
- After power-up the store holds garbage. A GUI soft reset keeps it.

An emulator can accept the microcode and interpret packets directly. The
packet formats below are what ATI's microcode implements.

`PM4_MICRO_CNTL` 0x7FC bit 30, FREERUN, starts the microengine **[D]**.
Writing 0 stops it ("single-stepping mode") **[S]**.

On the card **[H]**:

- **FREERUN is set by a PCI reset and by a GUI soft reset** (after power-up the register read
  0x400010A1). Mac OS 9 relies on that: it never writes this register **[D]**. A driver that
  wants the CCE stopped has to write 0 after its soft reset, not only before.
- PIO modes do need it. With it clear, packets wait in the FIFO with GUI_STAT
  showing busy, and run as soon as it's set. The microengine takes the first two
  dwords out of the FIFO even while stopped.
- Bits 13:0 read back something that changes with what the microengine is doing:
  0x3FFF whenever it was idle, 5 when stopped with packets waiting.

ATI's sequences **[S]**:

- **Start:** load the microcode, soft-reset the engine, write
  PM4_BUFFER_CNTL (mode, plus the ring size in bus-master modes), then set
  FREERUN. Bus-master modes also need BUS_CNTL's BUS_MASTER_DIS cleared.
- **Stop:** in bus-master modes write PM4_BUFFER_DL_WPTR with the DL_DONE
  flag ORed in, wait for idle, write 0 to PM4_MICRO_CNTL, soft-reset the
  engine, then set PM4_BUFFER_CNTL to NONPM4.
- **Switching between PIO drawing and the CCE** needs an empty command FIFO
  and GUI_STAT bit 31 clear first, or the chip can hang. So can a badly formed
  packet.

### Which microcode drivers load **[D]**

Compared word by word, allowing for moved branch targets and constants:

| Driver                                | Image                                                            |
|---------------------------------------|------------------------------------------------------------------|
| Mac OS 9 (uploads captured in MAME)   | the Mac image                                                    |
| Mac OS X 10.4 (ATIRage128.kext)       | the Mac image, identical                                         |
| Linux r128 DRM (2.6.28)               | the Mac image's handlers, without packets 0x27, 0x30 and 0x31    |
| Windows XP 6.13.3279 (ati2dvaa.dll)   | two copies of one program, chosen by chip family; see below      |

Mac OS 9 loads it three times in a row while starting up and not again when 3D
starts. XP's two copies differ only in where their constants and scratch words
sit. Going by its family codes, every chip its INF lists gets the same copy.

XP's program differs from the Mac image in these packets only:

| Packet              | Mac, Linux                               | Windows XP                     |
|---------------------|------------------------------------------|--------------------------------|
| SMALL_TEXT (0x13)   | purges the pixel cache first             | doesn't                        |
| HOSTDATA_BLT (0x14) | purges the pixel cache first             | doesn't                        |
| 0x26                | no flush                                 | writes FLUSH_1 first           |
| 0x28                | not handled (treated like NOP)           | FLUSH_7, then BITBLT           |
| LOAD_PALETTE (0x2C) | streams the entries                      | writes FLUSH_1 after each one  |

"Purges" is a call to the routine the PURGE packet (0x2D) uses, which writes
PC_GUI_CTLSTAT = 0x100. Everything else in the packet table below, both 3D draws
included, is the same code in all of them, so what one driver's traffic shows
about those packets holds for the others. Other Windows versions haven't been
checked.

### Reading the microcode **[D]**

Enough is understood to follow a handler. This was worked out from the images,
not from documentation:

- Words 4–12 are a table of start addresses for type 3 opcodes 0x10–0x33, one
  byte each, lowest byte first.
- In words that write a register, the low 10 bits of DATAL are its dword index
  from 0x1000. So 0x3D65 writes 0x1594 (DST_X_Y).
- DATAH is an operation code. 2 jumps to the address in DATAL's low byte, 0xC
  calls it and 3 returns.

Things the handlers show (all confirmed on the card since):

- **BITBLT** works out the copy direction (DP_CNTL_XDIR_YDIR_YMAJOR), writes
  DST_X_Y, SRC_X_Y and DST_WIDTH_HEIGHT, and loops, so X is in the high half and a
  packet can carry several blits.
- **TRANS_BITBLT** writes CLR_CMP_CNTL, CLR_CMP_CLR_SRC and CLR_CMP_CLR_DST, then
  jumps into the BITBLT loop.
- **LOAD_PALETTE** writes its first dword to 0x1A20 (the source datatype), then
  MISC_3D_STATE_CNTL_REG = 0x100 (scaling) and 0x1968 = 0x1000, then streams the
  rest to 0x196C.

## PM4_BUFFER_CNTL 0x704 **[D]**

| Bits | Field |
|------|-------|
| 31:28 | Mode (below) |
| 27 | NO_UPDATE: don't write the read pointer back to memory |
| 4:0 | Ring size: 2^n *qwords* (2^(n+1) dwords) |

Modes:

| Mode | Name (r128_reg.h) | Primary FIFO depth |
|------|-------------------|--------------------|
| 0 | NONPM4: CCE off | — |
| 1 | 192PIO | 192 |
| 2 | 192BM | 192 |
| 3 | 128PIO_64INDBM | 128 |
| 4 | 128BM_64INDBM | 128 |
| 5 | 64PIO_128INDBM | 64 |
| 6 | 64BM_128INDBM | 64 |
| 7 | 64PIO_64VCBM_64INDBM | 64 |
| 8 | 64BM_64VCBM_64INDBM | 64 |
| 15 | 64PIO_64VCPIO_64INDPIO | 64 |

PIO modes are 1, 3, 5, 7 and 15. Bus-master ring modes are 2, 4, 6 and 8. With
nothing queued, PM4_STAT shows the depth in the table for every mode, and 192 in
mode 0 **[H]**. Filling the FIFO in the PIO modes takes one entry per dword
**[H]**.

The CCE FIFO holds 192 dwords **[S]**. Modes 7, 8 and 15 split it into 64 for
packets, 64 for vertex data and 64 for indirect buffers, and the guide says
only these three work with the vertex walker (3D_RNDR_GEN_INDX_PRIM) **[S]**.
It calls mode 15 64PIO_64VERPIO_64INDPIO.

**Mac OS 9 and Mac OS X run mode 7**: PIO for the primary queue, with bus-mastered
vertex and indirect buffers **[D]**.

## Free-entry and status registers

| Register | Notes |
|----------|-------|
| `PM4_STAT` 0x7B8 | Bits 11:0 = free primary FIFO entries. Bits 16, 17 and 31 are the same as in GUI_STAT (PM4 busy, microengine busy, GUI active) **[H]** |
| 0x740 (name unknown) | Mac OS 9's resource manager polls bits 7:0 (or 8:0) here for free PIO FIFO entries before each submission. It waits for at least 6, or for the size of what it's about to send. It writes 0 here when it resets the CCE **[D]**. **On the card it isn't a free count** **[H]**, see below |

Mac OS X waits for **at least 6 free entries in mode 7** before each
submission. **If it never sees them, it silently drops the buffer** **[D]**.
Whatever an emulator reports here must never read lower than that while idle.

**0x740 on the card [H].** It ignores writes, reads 0 after power-up and 0x1B0
after a soft reset, in every mode. It doesn't move while packets wait in the FIFO.
Once they have run it reads something else that depends only on which packets went
through since the reset (0x56D after one six-register burst, 0x293 after two). It
may be a debug register. The Radeon has CP_CSQ_CNTL at this address, with the
primary queue's count in bits 7:0, so the resource manager's check may be Radeon
code that happens to pass on a Rage 128 **[A]**. It doesn't always: 0x305, seen
after 23 bursts, has only 5 in bits 7:0.

## PIO FIFO window

Linux and Mac OS X alternate writes between `PM4_FIFO_DATA_EVEN` 0x1000 and
`PM4_FIFO_DATA_ODD` 0x1004. That's also ATI's sample code, which pads an odd
dword count with a Type 2 packet so the last pair is complete **[S]**. The Mac OS 9 resource manager instead writes
packets to **consecutive** addresses from 0x1000 (up to 0x1014 seen) **[D]**.

On the card **[H]**:

- **The window is 0x1000–0x12FF**, 192 dwords, in modes 7 and 15 (the others
  weren't tried). Packets written at 0x1300 and up don't run. They don't take
  primary FIFO entries, but leave the CCE busy until a soft reset, so 0x1300–0x13FF
  probably leads to another queue. The guide's memory map calls all of
  0x1000–0x13FF "CCE FIFO direct access" **[S]**.
- **Address bit 2 has to match the dword's place in the stream**: even dwords to an
  address ending in 0 or 8, odd ones to 4 or C. The rest of the address doesn't
  matter. Written to the wrong half, a dword is counted, but the CCE reads whatever
  that place held before.
- An odd number of dwords is fine. A three-dword packet runs at once, without
  padding, and the next one starts at an odd address.

The emulation takes the same window but ignores address bit 2.

Also see the BAR2 note in [pci-and-apertures.md](pci-and-apertures.md). On a
Beige G3, Mac OS 9 writes the FIFO at BAR2+0x5000.

## Ring buffer (bus-master modes) **[D]**

| Register | Notes |
|----------|-------|
| `PM4_BUFFER_OFFSET` 0x700 | Ring base. Keeps bits 24:7: an offset into the GART's window, whether or not the 32 MiB are added **[H]** |
| `PM4_BUFFER_DL_WPTR` 0x714 | Write pointer, in dwords. Writing it kicks the CCE |
| `PM4_BUFFER_DL_RPTR` 0x710 | Read pointer, in dwords. With the CCE off it can only be set to 0 **[H]** |
| `PM4_BUFFER_DL_RPTR_ADDR` 0x70C | Where to write RPTR back after fetching (unless NO_UPDATE) |
| `PM4_BUFFER_WM_CNTL` 0x708 | Watermarks |
| `PM4_BUFFER_ADDR` 0x7F0 | Reads 0, with the ring running too **[H]** |

From the guide **[S]**:

- The ring is a power of two in size, at least 2 dwords, and its base is
  128-byte aligned. The read pointer writeback address is 32-byte aligned.
- ATI's sample code puts the ring in the GART window by writing
  PM4_BUFFER_OFFSET = offset + 0x0200_0000.
- The CCE fetches from the ring when it holds more than L dwords, or the
  command FIFO has M or fewer entries, or the CCE FIFO has N or fewer. The
  sample code packs PM4_BUFFER_WM_CNTL as (K/64) << 24 | (N/4) << 16 |
  (M/4) << 8 | L/4, where K is how often (in dwords) the read pointer is
  written back. It uses L = 16, M = 8, N = 8 and K = 128.
- Fetching stops when RPTR reaches WPTR. Equal pointers mean an empty ring.

On the card **[H]** (pcipoke `rage128_bm.py`, as for the rest of the bus mastering below):

- It runs in modes 2, 4, 6 and 8.
- **Going round the end is broken.** RPTR wraps, but the first dwords after the end are fetched from behind it, not from
  the start. Linux calls this R128_BROKEN_CCE and copies the ring's first 32 dwords to just after its end **[D]**.
- The read pointer in memory follows as soon as the ring is empty, whatever K is.
- **It's written to the address in PM4_BUFFER_DL_RPTR_ADDR as it is**, not through the GART, with or without
  BM_PTR_FORCE_TO_PCI.

## Indirect buffers **[D]**

Write `PM4_IW_INDOFF` 0x738 (address), then `PM4_IW_INDSIZE` 0x73C (size in
dwords, 23 bits). Writing INDSIZE fires the buffer.

The guide **[S]** asks for an indirect buffer aligned to 4 KiB, gives INDOFF
as a byte offset and INDSIZE as an even dword count (pad an odd count with a
Type 2 packet), and allows the two writes either from the ring as a Type 0
packet or by PIO. Indirect buffers don't wrap.

Mac OS X sends INDOFF and INDSIZE as **one two-register Type 0 packet**
through the PIO FIFO. So an indirect buffer can start in the middle of
processing a Type 0 packet, and the outer packet's state has to survive it.

Mac OS X gives indirect-buffer addresses as plain GART offsets (masked to 25
bits). Linux ORs in the 32 MiB GART window base. Taking command-fetch
addresses as GART offsets either way handles both, and that's what the card does **[H]**.

On the card **[H]**:

- They work in modes 3, 5, 7 and 15, and from the ring. Any length will do, odd ones and 1 too.
- Address bit 2 is ignored: it fetches 8 bytes at a time.
- What's behind the buffer in the FIFO waits for its end. A packet can start in the buffer and go on in the FIFO.
- A buffer that fires another goes on to its own end first. Then the other runs.
- With BUS_MASTER_DIS set it waits, busy, and runs once the bit is cleared.
- INDOFF and INDSIZE written as registers, not in a packet, fire nothing (mode 7).
- 64 KiB take 890 µs, 74 MB/s, as NOPs or as register writes (33 MHz PCI, Intel 810). Longer streams reach 77 to 83 MB/s. What that means for
  games is in [3d-engine.md](3d-engine.md), "Pictures the card fetches itself".
- **A WAIT_UNTIL holds up the engine, not the CCE.** The CCE goes on fetching and parsing behind it until the engine's command FIFO is full. NOPs never get
  there, so 658 KB of them were fetched and gone before the wait ended.
- The same stream draws the same picture by PIO in modes 1 and 3 and from indirect buffers in modes 3 and 7.

## Bus-master address translation

Card addresses below 32 MiB are VRAM. Addresses 32–64 MiB are the GART
window. Command fetch (ring and indirect) always comes from system memory.

**On the Apple PCI card only command fetches go through the PCI GART [H].** 2D and vertices with an address of 32 MiB and
up use VRAM at that offset less 32 MiB, whatever BM_CHUNK_0_VAL has. A texture there hangs the engine, and a soft reset
doesn't help. Neither Mac OS tries: with this card both send vertices inline and keep textures in VRAM (seen in Chess,
Nanosaur and Unreal), with PCI_GART_PAGE bit 0 clear and BM_CHUNK_0_VAL = 0x0040_0000 **[D]**. AGP cards weren't tried.

How each bus-master client reaches system memory **[D]/[A]**:

- **AGP:** `PCI_GART_PAGE` bit 0 set. Bus address = `AGP_BASE` (0x170, keeps bits
  31:22 **[H]**) + offset into the window. The chipset's GART
  translates from there.
- **PCI GART:** `PCI_GART_PAGE` bit 0 clear. `PCI_GART_PAGE` bits 31:12 point
  to a flat table of little-endian dwords, one per 4 KiB page. Each entry is
  the page's bus address in bits 31:12. The manual describes this table as up
  to 8192 entries and bit 0 as "disable" **[M]**.
- **`BM_CHUNK_0_VAL` 0xA18** overrides the routing per client:

  | Bit | Override |
  |-----|----------|
  | 21 | BM_PTR_FORCE_TO_PCI: the RPTR writeback address is a raw bus address. Linux programs it this way for PCI cards |
  | 22 | BM_PM4_RD_FORCE_TO_PCI: command fetch uses the PCI GART even when AGP is selected. **Both Mac OSes set this on PCI cards.** The PCI card uses its GART without it too, and doesn't with PCI_GART_PAGE bit 0 set **[H]** |
  | 23 | BM_GLOBAL_FORCE_TO_PCI: everything uses the PCI GART. GUI DMA sets this too |

From the guide **[S]**:

- The card's 64 MiB address space is the frame buffer in its first 32 MiB and
  AGP or PCI GART memory in the next 32 MiB. An AGP address is AGP_BASE +
  (offset − 32 MiB). AGP_APER_OFFSET is that 32 MiB: it always reads 0x0200_0000 **[H]**.
- The PCI GART table is 32 KiB (8192 entries), 4 KiB aligned. It maps up to
  32 MiB on AGP cards but **only 4 MiB on PCI cards**. On the Apple PCI card command
  fetches reach all 32 MiB **[H]**.
- An AGP card must write PCI_GART_PAGE bit 0 = 1 at start-up to turn the PCI
  GART off. To force the PCI GART on an AGP card, set all three
  BM_CHUNK_0_VAL force-to-PCI bits.

**The card keeps the last page's translation [H]**, one for command fetches, until it fetches from another page. Writing
PCI_GART_PAGE, a soft reset or switching bus mastering off and on don't drop it. After changing an entry, fetch from another
page first. An entry's low 12 bits are ignored.

The CPU can only rewrite GART entries between command buffers. So caching
translations for the length of one buffer or primitive is safe.

## Packet formats **[S]/[D]**

Every packet starts with a header dword. Bits 31:30 give the type. The
guide's layouts match what the drivers send; unused header bits are reserved
(14:11 in Type 0, 29:22 in Type 1, 7:0 in Type 3, which should be 0)
**[S]**.

### Type 0: register writes

```
31:30  0
29:16  count: count+1 data dwords follow
15     ONE_REG: all data goes to the same register (else consecutive registers)
10:0   register dword index (register byte address >> 2)
```

### Type 1: two register writes

```
31:30  1
21:11  second register index
10:0   first register index
```

Two data dwords follow.

### Type 2: filler

`0x80000000`. No payload. Used to pad buffers to an even length.

### Type 3: commands

```
31:30  3
29:16  count: count+1 payload dwords follow
15:8   opcode (bit 7 = the "CNTL_" form, which starts with GUI master control state)
```

## Type 3 opcodes

The opcode is shown without bit 7. The `CNTL_` form is opcode | 0x80. Payload
layouts are as implemented and confirmed against driver output. Names follow
the r128 DRM where it has them.

The guide **[S]** documents the 2D packets only in their `CNTL_` form (PAINT
as 0x91 and so on), except NEXTCHAR (0x19), PLY_NEXTSCAN (0x1D), SET_SCISSORS
(0x1E) and SET_MODE_24BPP (0x1F), which take no GMC. It has no BITBLT
(0x12/0x92). The layouts below describe the data after the `CNTL_` header.
Where the guide and the emulation disagree, the conflict is listed in
[open-questions.md](open-questions.md).

| Op   | Name                  | Notes                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
|------|-----------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| 0x10 | NOP                   | Skips its payload **[S]**                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
| 0x11 | PAINT                 | After the header: pairs of (top << 16 \| left), (bottom << 16 \| right) **[S]**, **bottom-right exclusive** **[H]**. Negative corners work; an empty or inverted rectangle draws nothing. Coordinates are at least 16-bit signed, not the 14 the guide asks for: a right edge of 0x7FFF fills to the scissor, as 86Box says Windows 95 relies on **[H]**                                                                                                                                                                                                                 |
| 0x13 | SMALL_TEXT            | Glyphs of up to 255×255, for text **[S]**. Foreground colour, then the baseline origin (y << 16 \| x), then per glyph a geometry dword and its bitmap. Geometry: ΔX in 7:0 (step from the previous glyph's origin), ΔY in 15:8 (glyph top above the baseline), W in 23:16, H in 31:24. Both deltas are signed and H is 31:24, as in the guide's sample code (its table says 31:25) **[H]**. A 0×0 glyph only moves the origin **[H]**. The bitmap is ceil(W·H/32) dwords of rows packed with no padding, MSB first within each byte, bytes in memory order               |
| 0x12 | BITBLT                | Triples of (srcX << 16 \| srcY), (dstX << 16 \| dstY), (w << 16 \| h), any number of them. Overlapping copies come out right in every direction **[H]**                                                                                                                                                                                                                                                                                                                                                                                                                  |
| 0x14 | HOSTDATA_BLT          | Foreground and background colours (always present, ignored unless the source is mono), then for each bitmap: (y << 16 \| x), (h << 16 \| w), dword count, then the data **[S]**. A packet can carry several bitmaps. The guide's use for it is large text. The count is honoured: extra data is dropped, and a bitmap short of data is finished from the engine's 8-dword buffer, as HOST_DATA_LAST does **[H]**                                                                                                                                                         |
| 0x15 | POLYLINE              | Points as (y << 16 \| x), i.e. DST_Y_X packing **[S]**. Each segment is a line of max(dx, dy) pixels, without its end point, BRES_SIGN clear **[H]**. With DP_CNTL DST_LAST_PEL set, **every** segment draws its end point, so shared points are drawn twice, which shows with an XOR ROP **[H]**. Mac OS 9 sets it around each polyline **[D]**. A brush pattern starts at pointer 0 and runs on from segment to segment: the packet clears BRUSH_Y_X, so a header's origin is lost **[H]**                                                                             |
| 0x16 | SCALING               | SCALE in the guide. Header, then an 11-dword scaler block (below). Mac OS 9 presents RAVE frames rendered at a lower resolution with CNTL_SCALING (0x96, 16 dwords) **[D]**                                                                                                                                                                                                                                                                                                                                                                                              |
| 0x17 | TRANS_SCALING         | Header, CLR_CMP_CNTL, CLR_CMP_CLR_SRC, CLR_CMP_CLR_DST, then the scaler block                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| 0x18 | POLYSCANLINES         | An entry count, then per entry a span count, (height << 16 \| y) and the spans as (x_end << 16 \| x_start), **end exclusive** **[H]**, as in the guide **[S]** and 86Box **[8]**. An entry may have no spans, and the packet may stop after its header to set up PLY_NEXTSCAN **[H]**                                                                                                                                                                                                                                                                                    |
| 0x19 | NEXT_CHAR             | No GMC. (y << 16 \| x), (h << 16 \| w), then the bitmap dwords, drawn with the state and colours already set **[S]**. 86Box uses it after a HOSTDATA_BLT or PAINT_MULTI that set the state up **[8]**. Works after a HOSTDATA_BLT or PAINT_MULTI with only a header, laid out by the source type in that header **[H]**                                                                                                                                                                                                                                                  |
| 0x1A | PAINT_MULTI           | Pairs of (x << 16 \| y), (w << 16 \| h). Note the different packing from PAINT **[S]**. Checked on the card with a solid brush: right and bottom exclusive **[H]**                                                                                                                                                                                                                                                                                                                                                                                                       |
| 0x1B | BITBLT_MULTI          | As BITBLT **[S]**, **[H]**. The guide labels the second dword the destination's "bottom-right corner"; it is the top-left **[H]**. The microcode picks the copy direction                                                                                                                                                                                                                                                                                                                                                                                                |
| 0x1C | TRANS_BITBLT          | Header, CLR_CMP_CNTL, CLR_CMP_CLR_SRC, CLR_CMP_CLR_DST, then BITBLT triples, any number of them **[H]**. The guide has one blit with X in the low halves **[S]**; that's wrong                                                                                                                                                                                                                                                                                                                                                                                           |
| 0x1D | PLY_NEXTSCAN          | No GMC. (height << 16 \| y), then spans (end << 16 \| start), drawn with the current settings **[S]**, any number of them, end exclusive **[H]**                                                                                                                                                                                                                                                                                                                                                                                                                         |
| 0x1E | SET_SCISSORS          | (top << 16 \| left), then (bottom << 16 \| right) inclusive, 14-bit fields **[S]**, **[H]**                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| 0x1F | SET_MODE_24BPP        | One dword: nonzero sets the microcode's 24 bpp flag, 0 clears it **[S]**. The NT driver closes each batch with value 1 **[D]**. While it's set, X in scissors is turned into byte columns, left × 3 and right × 3 + 2, both in SET_SCISSORS and in packet headers **[H]** (first read from the microcode by 86Box)                                                                                                                                                                                                                                                       |
| 0x20 | 3D_SAVE_CONTEXT       | Ignored                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| 0x21 | 3D_PLAY_CONTEXT       | Ignored                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| 0x23 | 3D_RNDR_GEN_INDX_PRIM | Vertex buffer address (an offset into AGP space **[S]**), vertex count, VC_FORMAT, VC_CNTL, then indices (two 16-bit indices per dword, low half first, an odd count padded with 0) when walk = 1. With no indices the whole buffer is drawn **[S]**. See [3d-engine.md](3d-engine.md)                                                                                                                                                                                                                                                                                   |
| 0x25 | 3D_RNDR_GEN_PRIM      | VC_FORMAT, VC_CNTL, then the vertices inline (walk = 3). Works in every PIO mode **[H]**                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| 0x26 | ?                     | Writes its payload out in a loop. Not decoded. XP's microcode writes FLUSH_1 first **[D]**                                                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| 0x27 | ?                     | Writes FLUSH_7 and WAIT_UNTIL, then more state. Not decoded. Not in Linux's microcode **[D]**                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| 0x28 | ?                     | Only in Windows XP's microcode: writes FLUSH_7, then works exactly as BITBLT, header included **[H]**. With the Mac image it does nothing **[H]**                                                                                                                                                                                                                                                                                                                                                                                                                        |
| 0x2C | LOAD_PALETTE          | A source datatype (1 = 4 bpp, 2 = 8 bpp), then the entries as ARGB8888, from entry 0 **[H]**. The guide calls the first dword a size code **[S]**. The palette keeps them as **RGB565** (top bits), because the microcode writes 0x1000 to 0x1968 **[H]**.                                                                                                                                                                                                                                                                                                               |
| 0x2D | PURGE                 | Purges the pixel cache **[S]**. Ignored                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| 0x2E | NEXT_VERTEX_BUNDLE    | More indices for the previous 3D_RNDR_GEN_INDX_PRIM, drawn the same way **[S]**. Not emulated                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| 0x30 | ?                     | Writes the IDCT registers (0x1F80–0x1FBC). Not in Linux's microcode **[D]**                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| 0x31 | ?                     | One dword (0, 0x40, 0x100 or 0x400) around flushes and DVD motion compensation. Writes the IDCT registers; not in Linux's microcode **[D]**. Ignored                                                                                                                                                                                                                                                                                                                                                                                                                     |

Mac OS 9's packet set, from the RAVE engine **[D]**:

- PKT0 register bursts, including ONE_REG;
- 3D_RNDR_GEN_PRIM (0x25) and 3D_RNDR_GEN_INDX_PRIM (0x23);
- CNTL_HOSTDATA_BLT (0x94), CNTL_PAINT_MULTI (0x9A), CNTL_BITBLT_MULTI (0x9B);
- CNTL_SCALING (0x96).

### The CNTL_ header

The `CNTL_` forms start with GUI master control and the state it selects, in
this order **[H]** (checked with the Mac and Windows XP microcode; one routine in
the microcode reads it for every packet):

1. GMC (DP_GUI_MASTER_CNTL).
2. SRC_PITCH_OFFSET, if GMC bit 0 is set, whether or not the op has a source.
3. DST_PITCH_OFFSET, if GMC bit 1 is set.
4. SRC_SC_BOTTOM_RIGHT, if GMC bit 2 is set, likewise.
5. SC_TOP_LEFT then SC_BOTTOM_RIGHT, if GMC bit 3 is set.
6. Brush, by GMC brush type:
   - mono FG/BG: background colour, foreground colour, then the pattern;
   - mono FG/LA: foreground colour only, then the pattern;
   - pattern size: 2 dwords for 8×8, 1 for 1×8 and 32×1, 32 for 32×32;
   - 8×8 colour: 16, 32, 64 or 64 dwords at 8, 16, 24 or 32 bpp;
   - 8×1 and 1×8 colour: 2, 4, 16 or 16 dwords at 8, 16, 24 or 32 bpp;
   - solid: one colour;
   - none: nothing.
7. BRUSH_Y_X, if GMC bit 31 is set.
8. **[A]** DP_SRC_FRGD_CLR then DP_SRC_BKGD_CLR, for ops whose source is mono (blits
   with SRC_DATATYPE ≠ 3, and HOSTDATA_BLT).

ATI's NT driver sends CNTL_BITBLT with all four GMC bits 0–3 set, in 9
dwords. The Mac drivers set the destination-clip bit on CNTL_HOSTDATA_BLT
**[D]**.

The brush sizes above are all measured **[H]** (the mono types 2–7 take one dword).
The 8×1 and 1×8 colour brushes take 16 dwords at 24 and 32 bpp, twice what they need:
at 32 bpp only the first 8 are used (seen with 1×8). A packet that sends 8 loses its
first rectangles to the brush.

The guide **[S]** differs from this list in two places:

- Its brush sizes: types 0/1 send two pattern dwords, 2–7 one, 8/9 32, 10
  16 × bytes per pixel, 11/12 2 × bytes per pixel, 13 one colour and 15
  nothing. Mono types send the background colour first, and only the FG/BG
  types send it. For 24 bpp it says both "3 bytes" and "still 4 bytes" per
  pixel; 4 is right. Its 11/12 size is wrong at 24 and 32 bpp.
- The source colours (item 8) are part of each packet's own data in the
  guide: HOSTDATA_BLT always carries both, SMALL_TEXT only the foreground.
  It has no mono source for BITBLT_MULTI.

The mono brush layout (BG+FG for FG_BG, FG only for FG_LA) was first read from Mac
OS 9 paint packets **[D]** and holds for every mono size **[H]**.

### Scaler block (SCALING / TRANS_SCALING) **[8]/[S]**

Eleven dwords, after 86Box, with the guide's descriptions:

| #  | Contents                                                                                                                                                                                                                                                                     |
|----|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| 0  | MISC_3D_STATE_CNTL_REG. SCALE_3D_FN = 1 scales. Bit 10 replicates pixels instead of filtering; it works, but reads back 0 **[H]**. Bits 23:16 are the blend functions                                                                                                        |
| 1  | TEX_CNTL_C. Bit 7 fog, 8 dither, 9 alpha blending, 10 alpha test **[S]**                                                                                                                                                                                                     |
| 2  | PRIMARY_TEXTURE_COMBINE_CNTL **[S]**, written to 0x1A08, which is PRIM_TEXTURE_COMBINE_CNTL_C. Function 0 passes the texel on, reserved ones give 0 **[H]**                                                                                                                  |
| 3  | Source datatype (texture format codes) in 3:0, palette select in 7:4 **[S]**. The palette's format in 9:8 **[H]**                                                                                                                                                            |
| 4  | Source offset in 25:0, tiling mode in 31:30 (0 linear, 1 tiled by the application, 2/3 tiled surface) **[S]**. On the card these do nothing **[H]**                                                                                                                          |
| 5  | Source pitch, in units of 8 pixels, in bits 8:0. Bits 20:17 pick which TEX_n_OFFSET (0–10) or SEC_TEX_n_OFFSET (11–15) supplies the source **[S][H]** and should be 0. Bits 31:30 multiply the pitch by 2 or 4 **[S]**, but dword 6 overwrites them **[H]**                  |
| 6  | Source start in **half pixels**, Y in 27:16, X in 12:0 **[H]**. Bits 31:30 replace dword 5's: 1 doubles the pitch, 2 quadruples it. Bit 28 hangs the engine. The microcode writes it to 0x19D8, another way to write SCALE_HACC and SCALE_VACC. The guide: reserved, write 0 |
| 7  | X increment, signed 16.16 **[H]**. The guide has 4.12, in bits 19:4                                                                                                                                                                                                          |
| 8  | Y increment, the same                                                                                                                                                                                                                                                        |
| 9  | (dst_x << 16) \| dst_y, 14-bit signed                                                                                                                                                                                                                                        |
| 10 | (height << 16) \| width                                                                                                                                                                                                                                                      |

TRANS_SCALING puts CLR_CMP_CNTL and the source and destination reference
colours in front of these eleven **[S]**.

The destination, clipping, ROP, colour compare and write mask come from the
GMC header, as for a blit.

On the card **[H]**, with 32 bpp source and destination:

- Alpha comes out as 0xFF, even in a 1:1 copy, unless SCALE_3D_CNTL bit 30 is set.
- Replicating takes the texel at (start × ½ + i × increment), rounded down.
- Filtering is the textures', unless 3D drawing left T's wrap mode at border (see below).
- TRANS_SCALING compares the key after alpha is replaced, so the key needs alpha 0xFF.
  It also **compares the wrong pixel**: whether pixel X is drawn depends on the colour of
  pixel X ^ 1, the other one of its aligned pair on the destination. If that's left of
  the rectangle, the row before supplies it. That's so at every depth and scale, but only if the
  rectangle starts at an odd pixel; at an even one it compares the right one. TRANS_BITBLT always does.
- 8 bpp sources work with a palette from LOAD_PALETTE. 4 bpp ones (datatype 1) aren't
  packed: each texel takes a byte, and its low nibble is the index. The pitch counts
  bytes to match.

The same registers can be written directly, which tells more about how the scaler works: see
"Scaler registers" in [2d-engine.md](2d-engine.md). The packet leaves SCALE_SRC_HEIGHT_WIDTH as it
is, and that's where the source ends, if it isn't 0. It leaves PRIM_TEX_CNTL_C as it is too, but for the
datatype. If that has wrap mode 3 (border) for T, the border colour gets into the filtered picture.

The Mac OS 9 driver leaves the colour compare enabled after a TRANS_BITBLT, so
a following SCALING inherits it **[D]**.
