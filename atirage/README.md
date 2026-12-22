# ATI mach64-family 3D Rages — emulation reference notes

Notes on the 3D chips of the mach64 family, the Rages before the Rage 128. In MAME these are the `atirage`
device's 3D side. MAME's Power Mac G3 (`powermacg3`, `macgazelle`) uses a RAGE II, and the trayloading iMac G3
(`imacg3`) uses a RAGE IIC. Nothing in MAME uses the Rage Pro yet.

| Family         | Chips                               | Internal codes | 3D triangle path                             |
|----------------|-------------------------------------|----------------|----------------------------------------------|
| 3D RAGE        | mach64 GT (4754 rev 00)             | 0x102          | trapezoid walker, software pre-step, no Z    |
| RAGE II family | RAGE II, II+, IIC, LT               | 0x201–0x303    | trapezoid walker, quadratic S/T, subdivision |
| Pro family     | LT Pro, Mobility, Rage Pro, Rage XL | 0x304–0x415    | setup engine (vertex burst + ONE_OVER_AREA)  |

The Rage 128 is a different design with a different register layout. Its notes are in [../rage128/](../rage128/).

## Files

| File                                                   | Contents                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
|--------------------------------------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| [rage-mac-ati3daccel.md](rage-mac-ati3daccel.md)       | The Mac OS 9 "ATI 3D Accelerator" RAVE extension: container, chip identification table (PCI device + revision → internal code), register access (FIFO, cacheable alias), the RAVE interface, and the first measurements of both triangle paths                                                                                                                                                                                                                                |
| [rage-mac-suite-results.md](rage-mac-suite-results.md) | What that extension writes to the chip, from about 12,800 test cases. Covers vertex snapping, edge setup, iterators, the Pro setup burst, every state register it touches, the RAVE tag map, blending, fog, textures and palettes, primitives, and family differences. It has its own changelog.                                                                                                                                                                              |
| [macrun.zip](macrun.zip)                               | **macrun**: a pure-Python PowerPC interpreter and fake mach64 that runs the real extension and logs every register write, plus the test suite (`tools/suite.py`) that produced the results. The extension is not included; see the zip's README.                                                                                                                                                                                                                              |
| [rage-mac-suite-scripts/](rage-mac-suite-scripts/)     | Analysis scripts for the suite's `results/*.jsonl.gz`: `tagdiff2.py` (tag → register diffs), `progather.py` (Pro burst vertex matching), `snapcheck.py` (snap tie rule), `edgecheck2.py`, `edgecheck_prestep.py`. `m64.py` is the shared loader. `tagdiff.py` is the superseded first version.                                                                                                                                                                                |
| [rage-pro-3d-registers.md](rage-pro-3d-registers.md)   | What the Windows 9x ATI3DCIF.DLL 4.10.2690 and MACXDD32.DLL 4.10.2359 write to the chip: SCALE_3D_CNTL, texture, palette and chroma-key registers, the Pro setup engine, perspective, ALPHA_TST_CNTL, the driver's texture tiler (closed form), and the RAGE II / 3D RAGE triangle path. Source of the [W] tags.                                                                                                                                                              |
| [rage-pro-3dcif-sdk.md](rage-pro-3dcif-sdk.md)         | ATI's 3D RAGE PRO SDK 4.1 (the ATI3DCIF API): features per generation, the render-state model and value ranges, the texture tiling and VQ formats, the .VQT file layout, and notes for PPDL. API level, no registers.                                                                                                                                                                                                                                                         |
| [cifrun.zip](cifrun.zip)                               | **cifrun**: the Windows counterpart of macrun. A freestanding 32-bit Linux program that loads ATI3DCIF.DLL 4.10.2690, stubs its imports and logs every register write, with 21 CIF scenarios and fitting scripts in `analysis/`. The DLL is not included; see the zip's README.                                                                                                                                                                                               |
| [ragepro_tile_driver.py](ragepro_tile_driver.py)       | Port of the MACXDD32.DLL texture tiler. Checks it against the SDK Knight demo's tiler for every size, and checks the closed form in rage-pro-3d-registers.md. Needs the Knight port `ragepro_tile_check.py`, which is not in the repository.                                                                                                                                                                                                                                  |
| [ati_unpack.zip](ati_unpack.zip)                       | Unpackers for ATI's self-extracting Win 3.1 driver installers (W31-3098.EXE kind): `ati_shr.py` (installer entries), `blast.py` (PKWARE DCL implode), `lh5.py` (LHA -lh0-/-lh5-).                                                                                                                                                                                                                                                                                             |
| [imac-rom-rage-iic-init.md](imac-rom-rage-iic-init.md) | The onboard RAGE IIC's cold-boot sequence from the trayloading iMac G3 boot ROM's FCode: register access path, core registers, memory-type table, PLL writes, DLL and SGRAM setup, memory sizing, and what the FCode leaves to the Mac OS driver. Starting point for the Rage II+DVD bring-up in pcipoke.                                                                                                                                                                     |
| [imac-rom-tools/](imac-rom-tools/)                     | `newworld_bootrom.py` (decompresses the NewWorld boot ROM's Open Firmware parts and pulls out the FCode images and PEF drivers) and `detok.py` (a small FCode detokenizer). The extracted ROM parts and listings are ATI/Apple code and are not in the repository.                                                                                                                                                                                                            |
| [rage2dvd-hardware.md](rage2dvd-hardware.md)           | What a real RAGE II+DVD does, measured with pcipoke: board and register facts, BIOS init, coordinate and scissor fields, the edge walk and its timing, lines, both dither modes, alpha, blending and fog, Z, texturing, the front-end scaler, colour compare, and what an emulator needs of it. The main reference for the RAGE II family.                                                                                                                                    |
| [rage2c-pci-hardware.md](rage2c-pci-hardware.md)       | A real RAGE IIC PCI (4756h rev 0x7A) in pcipoke, where it differs from the RAGE II+DVD: board, power-on state (SDRAM, PLL index not wrapping at 16), its BIOS init and memory sizing, HW_DEBUG bit 18, blend source codes 6 and 7, and the macrun replay against the II+DVD (2,522 of 2,558 cases identical). Its coordinate and scissor fields match the II+DVD's, TouchMaster II's value included.                                                                          |
| [rageiidvd-results/](rageiidvd-results/)               | Logs of run 20261210-135737 of the macrun streams on the RAGE II+DVD: `results.jsonl` (per-surface CRC, pixel count and bounding box), `summary.json`, `failures.jsonl`. The crops and the 86Box data file are too large for the repository.                                                                                                                                                                                                                                  |
| [86box-report.md](86box-report.md)                     | The findings for 86Box's developers, on their own: the RAGE IIC's scissors and TouchMaster II, and every rule where 86Box differs from the cards.                                                                                                                                                                                                                                                                                                                             |
| [rage2dvd-86box.md](rage2dvd-86box.md)                 | The two cards against 86Box's mach64 engine: where it stands now, case by case and rule by rule, then the record of the earlier rounds (the Mach64.Macrun suite, fields, 3D registers, edge walk, alpha, blending, Z, texturing, dithering), and how to redo the analysis.                                                                                                                                                                                                    |
| [86box-patches/](86box-patches/)                       | Patches against 86Box: `mach64-macrun-tests.patch` (the Mach64.Macrun suite) and `mach64-rage2-dither.patch` (the RAGE II uses the Rage Pro ordered-dither table) against master fc2e44d1c; `mach64-rage2-dither-tests.patch` (86Box's own tests after upstream took the dither change) and `mach64-rage2plus-card.patch` (the card's scissor, negative-Y and alpha behaviour, for the record) against 9dde9d77c. Independent; each names its base commit in its first lines. |
| [rage2dvd-86box-scripts/](rage2dvd-86box-scripts/)     | Analysis patches for 86Box: `analysis-card-rules.patch` (every measured rule behind a switch, against master d676a6aac), hooks for its 3D engine and the macrun suite (against older masters, named in each), and the dither and diffusion fitting scripts used in rage2dvd-86box.md.                                                                                                                                                                                         |

## Source tags

Each file defines its tags at the top. **The same letter can mean different things** in the Mac notes, the
Windows notes and `rage128/`; [S], [M], [D] and [N] are the ones to watch.

| Tag        | Mac notes (rage-mac-*)                                  | Windows notes (rage-pro-*)                             | rage128/                       |
|------------|---------------------------------------------------------|--------------------------------------------------------|--------------------------------|
| [M]        | emulated run of the real driver code (macrun)           | —                                                      | ATI's Rage 128 register manual |
| [S]        | static disassembly, or the suite's own inputs           | ATI's SDK documents                                    | —                              |
| [W]        | agrees with the Windows notes                           | —                                                      | —                              |
| [D]        | published header (DRM `mach64_drv.h`, Xorg `atiregs.h`) | —                                                      | seen in a shipping driver      |
| [N?] / [N] | name from the Mesa/DRM headers, as remembered           | name recalled from ATI's register guides               | —                              |
| [?]        | unconfirmed reading                                     | —                                                      | —                              |
| [C]        | —                                                       | ATI3DCIF.DLL 4.10.2690 disassembly                     | —                              |
| [DD]       | —                                                       | MACXDD32.DLL 4.10.2359 disassembly                     | —                              |
| [V]        | —                                                       | checked by running driver code (cifrun) or on SDK data | —                              |
| [I]        | —                                                       | inference, unverified                                  | —                              |
| [X]        | —                                                       | SDK sample code and white papers                       | —                              |
| [MAME]     | —                                                       | MAME mainline `atirage.cpp` at 812dce4c9ad2            | —                              |

## What MAME's atirage needs, in short

From the Mac driver's behaviour (details and evidence in the two rage-mac notes files):

- **PCI revision matters.** The extension identifies chips by exact device + revision. A RAGE IIC must report
  revision 0x3A, and device 0x4755 (RAGE II+DVD) gets no RAVE engine at all.
- **GUI_STAT must report free FIFO entries** in bits 25:16. The driver never reads FIFO_STAT, and it hangs if
  GUI_STAT says the FIFO is full.
- **All of HOST_DATA0–7 must feed host data.** Textures arrive as 32-byte bursts through a cacheable alias.
- **SCALE_3D_CNTL bits 12:11 are one field** (0 off, 1 alpha blend, 2 fog), so blending and fog never coincide.
  The Pro fogs blended triangles in software.
- **RAGE II family**: two trapezoids per triangle, edge registers per the Windows formula, colour iterators
  stepped along DST_CNTL bit 0, quadratic S/T, and the hardware pre-steps the trail edge itself.
- **Pro family**: one setup-engine burst per triangle at 0x6A0–0x6FF, kicked by ONE_OVER_AREA_UC (0x700). The
  palette is RGB565 in VRAM, loaded by a scaler pass. The second texture is set via SECONDARY_TEX_OFF,
  TEX_SIZE_PITCH 27:16 and DP_PIX_WIDTH 7:4.
- Vertices snap to quarter pixels with round-half-to-even on every chip.
- **Dithering (RAGE II+DVD, measured):** with SCALE_DITHER (bit 1) the RAGE II uses the Rage Pro's 4×8
  rank table and arithmetic. The Mac driver's usual mode (bit 1 clear) is a 4-bit carry per channel that runs on
  through every pixel walked, from span to span and triangle to triangle; see `rage2dvd-hardware.md`, "Dithering".
- **Tiled textures (Pro)** use the Windows driver's swizzle, not the SDK demo's; the closed form is in
  `rage-pro-3d-registers.md`.

## Still to add

- `ragepro_vqt_decode.py`: the VQ texture decoder used to check the VQ notes in `rage-pro-3dcif-sdk.md`. It has
  been lost, but the notes describe the format and the .VQT layout, so it can be rewritten from them.
- `ragepro_tile_check.py`: the port of the Knight demo tiler that `ragepro_tile_driver.py` loads.

ATI's own files (the Mac extension, the Windows DLLs and installers, the SDK) stay out of the repository.

## Provenance

- The Mac OS 9 extension "ATI 3D Accelerator" 5.0.4 (2001-03-07), run in macrun and read in disassembly.
- The Windows ATI3DCIF.DLL (4.10.2690) and MACXDD32.DLL (4.10.2359), from the June 1998 driver release, and
  ATI's 3D Rage Pro SDK 4.1.
- Register and field names cross-checked against NetBSD's copy of the DRM `mach64_drv.h` and Xorg's
  `xf86-video-mach64` (`atiregs.h`, `atimach64render.c`), where they could be fetched.
- Real hardware: a RAGE II+DVD (since 2026-12-10) and a RAGE IIC (since 2026-12-17), both PCI, in the pcipoke rig;
  see `rage2dvd-hardware.md` and `rage2c-pci-hardware.md`. The macrun streams have been replayed on both and the
  surfaces compared with 86Box's mach64 3D engine; see `rage2dvd-86box.md`.
