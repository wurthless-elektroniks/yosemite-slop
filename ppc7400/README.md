# PowerPC 7400 (G4) — emulation reference notes

What the 7400 does where the manuals leave it open, measured on two Power Macs under Mac OS X 10.4.11. For a CPU core
that already does the 750 (G3): the 7400 adds AltiVec and `dcba`, and its `fres` and `frsqrte` give different values.

## What an emulator needs

- **Estimates:** the six estimate instructions have fixed, simple rules. [ppcref/est7400.c](ppcref/est7400.c)
  implements them exactly, in integer-only C with no dependencies. See [estimates.md](estimates.md).
- **Denormals in Java mode** raise the AltiVec assist exception (0x1600), and the OS makes up the result. Don't put the
  OS's results into the CPU core. See [altivec.md](altivec.md).
- **`dcba` clears the 32-byte block**, like `dcbz`. It isn't a no-op.
- **Everything else in AltiVec is as documented.** 156 of the 162 instructions match QEMU 8.2.2 in every bit the
  architecture defines. The other six are the four estimates, and two conversions where Mac OS X is the one that differs.

## Files

| File                                               | Contents                                                                       |
|----------------------------------------------------|--------------------------------------------------------------------------------|
| [estimates.md](estimates.md)                       | vrefp, vrsqrtefp, vlogefp, vexptefp, fres, frsqrte: rules, special values      |
| [altivec.md](altivec.md)                           | Java mode and the assist exception, undefined results, differences from QEMU   |
| [ppcref/](ppcref/)                                 | The test program: records results on hardware, checks an emulator against them |
| [ppcref/est7400.c](ppcref/est7400.c)               | The estimates in C                                                             |
| [ppcref-tiger-ppc.tar.gz](ppcref-tiger-ppc.tar.gz) | ppcref built for Mac OS X 10.4 PPC                                             |
| [recordings/](recordings/)                         | The results from the Sawtooth, for `ppcref compare` (gunzip them first)        |

## Hardware

| Machine                | CPU           | Recorded                                                                |
|------------------------|---------------|-------------------------------------------------------------------------|
| Sawtooth (PowerMac3,1) | 7400, 400 MHz | `sawtooth.bin`: 104,570 cases. `sawtooth-dense.bin`: 98,808 cases       |
| Yikes! (PowerMac1,2)   | 7400, 448 MHz | The same 104,570 cases, with identical results, so that file isn't here |

`sawtooth.bin` covers all 162 AltiVec instructions, `dcbz`, `dcba`, `fres` and `frsqrte`. `sawtooth-dense.bin` runs the
estimates over every input bit that matters, and denormals in Java mode.

To check an emulator, run this inside the emulated Mac, or connect the emulator in `ppcref/backend_emu.c`:

    make -C ppcref
    gunzip -k recordings/sawtooth.bin.gz
    ppcref/ppcref compare recordings/sawtooth.bin

## Source tags

| Tag | Meaning                                                      |
|-----|--------------------------------------------------------------|
| [H] | Measured on the hardware                                     |
| [M] | MPC7410/MPC7400 RISC Microprocessor Reference Manual, Rev. 2 |
| [I] | Inferred from the measurements                               |

## Open questions

- Whether the 7410, 745x and 970 use the same estimates. Only the 7400 has been measured.
- Where `vsl` and `vsr` take the carry bits from when the shift counts differ (undefined, see altivec.md).
- What the assist handler in 10.4.11 looks like. The one in Apple's published xnu-792 (`osfmk/ppc/AltiAssist.s`) only
  switches Java mode off and retries, which isn't what these machines do.
- User mode only: privileged instructions and the exceptions themselves haven't been tested.
