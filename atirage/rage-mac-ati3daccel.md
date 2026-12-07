# ATI 3D Accelerator (Mac OS 9) — pre-Rage 128 RAVE engine notes

Source: the Mac OS 9 extension "ATI 3D Accelerator" 5.0.4 (`vers` 1: "5.0.4, ©1996-2001 ATI Technologies";
`vers` 2: "Mac OS CPU Software 5.9"; PEF timestamp 2001-03-07). It covers every mach64-family 3D chip
(3D RAGE, RAGE II/II+/IIC, RAGE LT, LT Pro, Mobility, Rage Pro, XL). The Rage 128 has its own
extension ("ATI Rage 128 3D Accelerator").

Tags: **[M]** seen in emulated runs of the real PPC code (macrun harness, below);
**[S]** read statically from the disassembly; **[W]** agrees with the Windows ATI3DCIF.DLL notes;
**[?]** register name or meaning not confirmed.

**Scope.** This file covers the extension itself: container, chip identification, register access and
the RAVE interface (§1–4), plus the first measurements of the triangle paths (§5–6). The register-level
results from the full macrun test suite are in [rage-mac-suite-results.md](rage-mac-suite-results.md). That
file is authoritative where the two differ. Corrections made after the suite runs are marked *(updated)*.

Register offsets use ATI's combined numbering: block 0 = 0x000-0x3FF, block 1 = 0x400-0x7FF
(so VERTEX/setup registers are 0x6xx/0x7xx, `ONE_OVER_AREA_UC` = 0x700).

## 1. Container

- PEF, `pwpc`, 3 sections: code 0xE2748 bytes (927 KB), pattern-initialised data 0xB460, loader. [S]
- Exports `TtRegister` (code start, also the init routine) and `TtDeRegister`. Same entry
  names as the Rage 128 extension. [S]
- RAVE engine name string: "ATI 3DRage QD3D Rave Engine", the same string the Rage 128
  extension uses. They are one code base, split by chip family. [S]
- Imports: MathLib (`sqrt`, `exp`), InterfaceLib (regions, `BlockMove`, `NewPtrSysClear`,
  `Microseconds`, `CompareAndSwap`, cursor), QuickDraw 3D Accelerator (`QARegisterEngine`,
  `QARegisterDrawMethod`), and **ATISmartMemory** (23 `ATIMM_*` calls). The Rage 128 extension uses
  ATIResManager (`ARM_*`) instead. There is no command-buffer layer here: all chip access is direct MMIO. [S]
- No traceback names. The code is mostly C++ (vtables in data, 534 TVectors), with a large
  table-driven span/triangle code base. [S]

## 2. Chip identification

`ATIMM_GetVRAMInfo` fills one 942-byte record per ATI device. Field 352 arrives as
`(PCI revision << 24) | PCI device ID`; `f_10000254` rewrites it to an internal chip code by
**exact** device+revision match. Anything else maps to 0. A device registers only if its code is ≥ 0x102.
Full table, brute-forced over device IDs 0x4740-0x475F / 0x4C40-0x4C5F and every revision: [M]

```
Code  PCI dev  Rev   Chip (my labels)
102   4754     00    3D RAGE (mach64 GT)
201   4754     01    RAGE II family
202   4754     41    RAGE II family
203   4754     1A    RAGE II family
204   4754     5A    RAGE II family
205   4754     9A    RAGE II family
206   4756     3A    RAGE IIC (PCI)
207   4757     3A    RAGE IIC (AGP)
208   4759     3A    RAGE IIC
301   4C47     00    RAGE LT
302   4C47     40    RAGE LT
303   4C47     80    RAGE LT
304   4C50     18    RAGE LT Pro
305   4C50     5C    RAGE LT Pro
306   4C50     9C    RAGE LT Pro
308   4C50     DC    RAGE LT Pro
308   4C49     DC    RAGE LT Pro
309   4C4D     64    RAGE Mobility
309   4C4E     64    RAGE Mobility
401   4750     1B    Rage Pro
402   4750     5B    Rage Pro
404   4749     1C    Rage Pro
405   4749     5C    Rage Pro
406   4750     5C    Rage Pro
407   4744     5C    Rage Pro
408   4742     5C    Rage Pro
415   474D     27    Rage XL
```

- Family byte: 1 GT, 2 RAGE II/IIC, 3 LT/LT Pro/Mobility, 4 Rage Pro/XL. The Rage 128 extension's
  "rejects < 0x500" (family codes 0x500-0x570) continues the same numbering. [M]
- **0x4755 (RAGE II+DVD "GU") is not in the table.** A machine that reports 0x4755, or a RAGE IIC
  with a revision other than 0x3A, gets no RAVE engine from this extension. For MAME, the PCI
  revision that atirage returns decides whether 3D works at all. [M]
- `f_10001034` derives a class word: `code & 0xFF00`, plus 0x1000 for codes 0x203-0x208 and 0x304-0x309.
  This extension only ever compares the class against 0x300/0x400; the 0x1000 flag's purpose is
  unknown here. (Windows had a similar 0x13xx class for the Rage Pro.) [S]

**Triangle path by code** (one Gouraud triangle on every code): [M]

```
Codes        Path                                   SCALE_3D_CNTL (Gouraud)
102          trapezoid walker, software pre-step    002900E5
201-303      trapezoid walker                       002902C5
304-415      setup engine (ONE_OVER_AREA_UC)        002900C5
```

So the RAGE LT (0x301-0x303) uses the RAGE II path, and the LT Pro/Mobility use the Rage Pro path.
**SCALE_3D_CNTL bit 9** is set on every RAGE II-family and LT chip (0x201-0x303), on both Gouraud and textured
draws. The Pro family sets it only with multitexture on, and the GT sets bit 5 instead. *(updated)* The Mesa
mach64 names, as remembered, are TEX_CACHE_SPLIT for bit 9 and TEX_CACHE_DIS for bit 5 (unconfirmed; see the
results file, §5). [M]

## 3. Register access

- Driver register base = `info[4] - 0x400`, where `info[4]` is the block-0 address. So the driver addresses block 1 at
  +0x000 and block 0 at +0x400, and every access is `lwbrx`/`stwbrx` (little-endian registers).
  The DAC is the one exception: one byte store to `DAC_REGS`+3. [S][M]
- **FIFO handling uses `GUI_STAT` (0x338) only. `FIFO_STAT` (0x310) is never read.** The free-entry
  count is `GUI_STAT[25:16]` (10 bits). The driver caches it in the device record (+952) and decrements per
  write. For large requests it first spins until `GUI_STAT` bit 0 (busy) is clear. **For MAME:** if
  `GUI_STAT[25:16]` reads 0, the driver hangs. It has to report free entries on every chip in the family,
  including the RAGE II. [S][M]
- **Cacheable register alias.** `ATIMM_Reserved7(device)` returns a second, cacheable mapping of
  block 0. The driver writes it with `dcbz` (establish line), plain stores, then `dcbst` + `sync`. That
  produces a 32-byte burst per line in ascending address order. It is used for: [S][M]
  - Rage Pro setup-engine vertex data (alias − 0x160 = 0x6A0, alias − 0x140 = 0x6C0), followed by an
    **uncached** write to `ONE_OVER_AREA_UC` (0x700) as the kick;
  - host-data texture uploads: bursts into `HOST_DATA0`..`HOST_DATA7` (0x200-0x21C). **For MAME:** every
    `HOST_DATAn` (0x200-0x23C) must feed the host-data path, not only `HOST_DATA0`.
  - Because of `dcbz`, words the driver doesn't store still go out as zeros in the burst. MAME's PPC has no
    cache model, so the stores reach the device in program order and `dcbz` writes zeros first.
    The end state is the same, because nothing in 0x6A0-0x6FF triggers anything. If the alias is NULL,
    the driver falls back to plain `stwbrx`. [S]
- Init writes from `TtRegister` (read-modify-write; the values shown assume zero read-back): [M]

```
Codes        Writes
102          HW_DEBUG |= 0x3
201-303      DAC_CNTL = 0x100; DAC_REGS byte 3 = 0; DAC_CNTL = 0; HW_DEBUG |= 0xB
304          BUS_CNTL |= 0x08000000; HW_DEBUG written back unchanged
305-415      BUS_CNTL |= 0x08000000; HW_DEBUG |= 0x00800000
```

  For 0x301-0x303 (RAGE LT), the device is **rejected** (`TtRegister` returns 3, no engine) when
  `R_074[7:4]` == 1. Other values pass. The meaning of register 0x074 is unknown. [M][?]

## 4. RAVE interface

- Engine `GetMethod` (TVector 0x20001250) answers tags 0-17 (`DrawPrivateNew` ... `AccessBitmapEnd`). [S][M]
- `DrawPrivateNew` accepts `kQADeviceMemory` (base address must be strictly **above** `info[0]`
  and inside VRAM) or `kQADeviceGDevice` (`gdRefNum` must equal `info[940]`). It writes the method
  pointers straight into the `TQADrawContext`. Only `SetNoticeMethod`/`GetNoticeMethod` go through
  `QARegisterDrawMethod`. [S][M]
- Buffers: back and Z buffers come from `ATIMM_AllocVRAM(dev, size, 4 / 8)`. The draw context
  sets `DST_OFF_PITCH`/`Z_OFF_PITCH` to them (offset in 8-byte units, pitch/8 in bits 31:22).
  Textures also live in `AllocVRAM` blocks: the RAVE `TQATexture*` is the block's client-data
  pointer (`block[12]`). [M]
- With no AGP (`info[364]` = −1), textures stay in VRAM. With AGP present, `ATIMM_AllocAGP` is used. [S]
- `RenderEnd` swaps with a 2D blit back→front (`DP_SRC` = 0x300, `SRC_OFF_PITCH` = back buffer). [M]
- The default Z state after `DrawPrivateNew`: `Z_CNTL` = 0x111 (RAVE default `kQAZFunction_LT`).
  The GT never writes Z registers, consistent with the original 3D RAGE having no Z buffer. [M]

## 5. RAGE II / IIC / LT triangle path (codes 0x201-0x303)

Same algorithm as the Windows DLL. **Everything checked so far matches. [M][W]**

- Two trapezoids per triangle. Per kick: `SRC_HEIGHT1` (0x194) = 0, lead `DST_BRES_ERR/INC/DEC`,
  `DST_CNTL`, start `DST_Y_X` (0x134; **X in bits 30:16, Y in 14:0, each 15-bit signed** *(updated)*), trail `TRAIL_BRES_*`, iterators,
  then `DST_BRES_LNTH` (0x120; trail start X in 31:16 | 0x8000, row count in 15:0 | 0x8000). The second
  trapezoid resends only `DST_CNTL`, trail registers and `DST_BRES_LNTH`; the iterators carry on. [M]
- Edge setup: **200/200 lead and 398/398 trail edges match the Windows formula** exactly
  (q(v) = round(4v)+1 for both x and y; INC = 4|dx|, DEC = −4dy; ERR as in the earlier notes). [M][W]
  `tools/edgecheck.py`.
- `DST_CNTL` = 0x8822 | bit 0 | bit 13 | bit 14 (values seen: 8822, 8823, A822, A823, C823, E823). [M][W]

### Iterator direction — settled *(updated)*

The Windows notes say "X inc in fill direction" and "bit 14 = fill L→R". On the Mac, **colour and
texture X increments follow `DST_CNTL` bit 0 (sign of the long edge's dx), not bit 14**. The suite's geom
rerun confirmed this on 7,625 of 7,626 triangles; bit 14 is irrelevant. The first measurement: [M]

```
bit0  bit14  colour X_INC measured along   triangles
0     0      -x                            16
0     1      -x                            16
1     0      +x                            12
1     1      +x                            15
```

The same holds for the texture quadratic (6/6 below). Bit 0 and bit 14 disagree on about half of all
triangles, so one of the earlier labels is probably wrong: either bit 0 is the span direction, or
the hardware steps iterators along bit 0 whatever the span order is. Either way, for emulation the safe
model is to evaluate iterators at **absolute offsets from the start pixel**, with
x measured as `dir·(X − X_start)`, `dir = bit0 ? +1 : −1`. Worth re-checking the Windows harness against this.

### Colour / Z iterators

16.16 for R/G/B (0x3C0/0x3CC/0x3D8, then X_INC, Y_INC, START), evaluated at the start pixel's centre
(x+0.5, y+0.5). In the edge walker's snapped coordinates, which carry a +¼ pixel bias, that is X+0.75, Y+0.75
*(updated: the results file uses this form)*. A hand check of one triangle matched to the LSB. [M][W]

### Texture (S/T quadratic) — confirmed and pinned down

- Registers per coordinate (S 0x340-0x354, T 0x358-0x36C): X_INC2, Y_INC2, XY_INC2, XINC_START,
  Y_INC, START. [M][W]
- The driver fits S, T **exactly through the 3 vertices and 3 edge midpoints**, with vertices
  **snapped to the nearest quarter pixel** (round(4v)/4; note that the edge walker's +1 is not used here). The perspective-correct s,t values
  come from the exact vertex data. Units for a 64×64 map are 1.0 = 2^26. With
  `S(x,y) = A + Bx + Cy + Dx² + Exy + Fy²` about the start-pixel centre (x along bit 0):

```
Register     Value
X_INC2       2D
Y_INC2       2F
XY_INC2      E
XINC_START   B + D
Y_INC        C + F
START        A
```

  so at pixel offset (i, j): `S = START + j·Y_INC + j(j−1)/2·Y_INC2 + i·(XINC_START + j·XY_INC2) + i(i−1)/2·X_INC2`.
  All 6 random perspective triangles match to within ±3 LSB (single-precision noise). [M] `tools/quadcheck.py`
- **Subdivision threshold:** a triangle is split once max(invW)/min(invW) > **1.2** (measured 1.20012). The threshold
  is the same for 64×64 and 256×256 single-level maps, and independent of the absolute W scale. The
  number of pieces grows with the ratio (about 15 pieces at ratio 4, about 40 at ratio 40, counting 2 trapezoid kicks per piece). Mipmapped textures are not tested yet. [M]
- Textured state seen (RAGE IIC, 64×64 ARGB16, single level): `TEX_SIZE_PITCH`[?] 0x370 = 0x666 (log2 6/6/6),
  level 0 in `TEX_6_OFF` (reversed numbering, as on Windows), `CLR_CMP_MSK` = 0x00F8F8F8 (Windows rule:
  bits that survive expansion to 8:8:8), `SCALE_3D_CNTL` 0x512902C5, switched to 0x51290285 just before the kick
  (FCN bits 7:6: 3 → 2). With modulate+highlight: 0x516902C5 / 0x51690285, and RGB iterators
  from `kd`; there are no specular iterators on this path. [M][W]

### 3D RAGE (code 0x102)

- Same register sequence, but `SCALE_3D_CNTL` is written 18 times before each triangle (likely a
  workaround), no Z registers, and the second trapezoid's trail edge is **pre-stepped in software**
  (on the test triangle x 301→300, ERR 482→−2402, i.e. `while err > 0: x += dir; err += dec`). The RAGE IIC gets the
  raw values. This matches the Windows "3D RAGE pre-steps in software" note and supports it being the
  RAGE II hardware rule. [M][W]

## 6. Rage Pro / LT Pro / Mobility / XL path (codes 0x304-0x415)

- Per triangle: `SETUP_CNTL` (0x704) = 4, `TEX_CNTL`[?] (0x374) = 0x00880070 (Gouraud) / 0x40880070
  (textured), `ALPHA_TST_CNTL` 0x1470 / 0x0470 (0x80000470 with highlight), one cache-line burst, then
  `ONE_OVER_AREA_UC` (0x700). [M]
- **The setup registers are laid out per component, with S/T/W interleaved per vertex** (names unconfirmed): [M][?]

```
Offset         Contents (vertices 1,2,3)                     Format
6A0-6A8        v3 secondary S/T/W with multitexture on,       float
               otherwise zeros from dcbz (updated)
6AC/6B0/6B4    S1 T1 W1                                       float: s·invW, t·invW, invW
6B8/6BC/6C0    S2 T2 W2                                       float
6C4/6C8/6CC    S3 T3 W3                                       float
6D0/6D4/6D8    SPEC_ARGB 1,2,3                                8:8:8:8: RGB ks·255 rounded, A = fog factor (updated)
6DC/6E0/6E4    Z 1,2,3                                        z · 0xFFFE0000 (16.16-ish)
6E8/6EC/6F0    ARGB 1,2,3                                     8:8:8:8, kd·255 rounded (textured)
6F4/6F8/6FC    X_Y 1,2,3                                      X in 31:16, Y in 15:0, ×4 (1/4 px)
700            ONE_OVER_AREA_UC (uncached kick)               float 1/(2·signed area)
```

  Gouraud triangles send only 0x6C0-0x6FF (16 dwords, from alias − 0x140). Textured triangles send
  0x6A0-0x6FF (24 dwords, from alias − 0x160). Vertices go out in submission order, not sorted.
  Linux/DRM headers put `VERTEX_1_S` at 0x640, so ATI may have another register map here, or these
  are aliases. This needs checking against a register reference. [M][?]
- **No subdivision on the Pro**, even at a W ratio of 50 (one kick). The RAGE IIC splits the same triangle into about 43 pieces (86 trapezoid kicks). [M][W]
- Specular is sent as packed ARGB at 0x6D0 (alpha byte 0 when fog is off; it carries the fog factor when fog
  is on, 255 = no fog). [M] *(updated)*

## 7. Open items *(updated)*

The open items from this first session were answered by the macrun test suite: the names of SCALE_3D_CNTL,
ALPHA_TST_CNTL and TEX_CNTL fields as far as they can be inferred, the span/iterator direction, mipmaps, alpha
blending, fog and chroma key. See [rage-mac-suite-results.md](rage-mac-suite-results.md), §12 for what is still
open. Two items from this list remain: the real names of 0x6A0-0x6FF, 0x370, 0x374 and 0x074, and the `info[]`
fields 12, 16, 32, 40 and 332, which are read at init but stubbed as zero.

## 8. The macrun harness

A pure-Python PPC user-mode interpreter plus a fake mach64, running the real extension code (like cifrun
on Windows). Needs Python ≥ 3.13 (`math.fma`); `quadcheck.py` also needs numpy.

The harness is in [macrun.zip](macrun.zip); its README has the full usage, including the test suite
(`tools/suite.py`). The extension itself is not in this repository. *(updated)*

```
python3 tools/pef.py ATI_3D_Accelerator.zip out      # unpack PEF (zipped on a Mac), relocate, list imports/exports
python3 tools/mkelf.py out/code.bin 10000000 out/code.elf
llvm-objdump -d --triple=powerpc out/code.elf > out/code.dis
python3 tools/annot.py out                            # TOC/glue/import annotations -> out/code.ann
python3 tools/scenarios.py chips                      # path per chip code
python3 tools/scenarios.py tri  3A004756              # one Gouraud triangle, register log
python3 tools/scenarios.py tex  5C004750              # textured triangle
python3 tools/scenarios.py subdiv 3A004756            # W-ratio threshold
python3 tools/edgecheck.py 3A004756 200               # Windows edge formula check
python3 tools/quadcheck.py 3A004756                   # S/T quadratic check (SNAP=0 for snapped vertices)
```

The first argument is `(PCI rev << 24) | PCI device`. `MACRUN_OUT` points at the unpacked `out/` folder.
The fake chip always reports an idle engine with 64 free FIFO entries, and logs every register write
(cache-line flushes are tagged `burst`).
