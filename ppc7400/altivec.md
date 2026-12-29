# AltiVec on the 7400

## Java mode and denormals

VSCR[NJ] = 0 selects Java mode. **The 7400 doesn't finish most denormal cases in
hardware.** It raises the AltiVec assist exception at 0x1600, and the OS makes up the result.

What traps in Java mode, from Tables 7-7 and 7-11 of the manual **[M]**:

| Instruction                       | Denormal operand                 | Denormal result |
|-----------------------------------|----------------------------------|-----------------|
| vaddfp, vsubfp, vmaddfp, vnmsubfp | Trap, unless an operand is a NaN | Trap            |
| vrefp                             | Trap                             | Trap            |
| vrsqrtefp, vlogefp                | Trap                             | Never happens   |
| vexptefp                          | 1.0, no trap                     | Trap            |
| vrfin, vrfiz, vrfip, vrfim        | Trap                             | Never happens   |
| vctsxs, vctuxs                    | Trap                             | Never happens   |
| vcfsx, vcfux                      | Not a float operand              | Never happens   |

The timing agrees **[H]**. These are the shortest times on the Sawtooth in timebase ticks (25 MHz, so 16 CPU clocks each),
including about 12 for the test routine itself:

| Instruction | Normal operand | Denormal, NJ = 1 | Denormal, NJ = 0 |
|-------------|----------------|------------------|------------------|
| vaddfp      | 12             | 12               | 40               |
| vrfin       | 12             | 12               | 39               |
| vctsxs      | 12             | 12               | 40               |
| vrefp       | 12             | 12               | 43               |
| vrsqrtefp   | 12             | 12               | 41               |
| vlogefp     | 12             | 12               | 41               |
| vexptefp    | 12             | 12               | 12               |
| vcmpgtfp    | 12             | 12               | 12               |

`vrefp` takes the same 43 ticks when only the result is denormal.

### What Mac OS X 10.4.11 returns

Only useful for emulating programs without a guest OS. A machine emulator should raise the exception instead.

- Mostly the correct IEEE result, with VSCR[NJ] left at 0.
- **vctsxs, vctuxs:** if any element is a denormal, VSCR[SAT] isn't set for the whole vector. Elements that no longer fit
  a float after scaling become 0 instead of saturating.
- **vrsqrtefp:** the operand is split into 1.m and 2^n, and the result is the product of the two estimates.
- **vrefp, vexptefp:** denormal results are truncated, not rounded.

## Undefined results

What the hardware leaves in places the architecture doesn't define **[H]**. Software shouldn't depend on any of it.

| Instruction         | Result                                                                                 |
|---------------------|----------------------------------------------------------------------------------------|
| lvebx, lvehx, lvewx | The rest of vD is 0                                                                    |
| mtvscr              | Reserved bits read back as 0                                                           |
| vsl, vsr            | With unequal counts, each word is shifted by the count in its own last byte, see below |

For `vsl` and `vsr`, zeros come in at the end of the vector. Where the bits carried between words come from isn't known.

## dcba

Clears the whole 32-byte block, like `dcbz` **[H]**. The architecture also allows it to do nothing.

## Against QEMU 8.2.2

`qemu-ppc -cpu 7400` against `sawtooth.bin`, comparing only what the architecture defines. 85,406 of the 104,570
cases match. The rest:

| Instruction    | Cases that differ | Why                                                                                  |
|----------------|-------------------|--------------------------------------------------------------------------------------|
| dcba           | 32 of 32          | QEMU does nothing                                                                    |
| vrefp          | 2,661 of 2,674    | QEMU returns the full-precision value                                                |
| vrsqrtefp      | 2,621 of 2,674    | The same                                                                             |
| vlogefp        | 2,577 of 2,674    | QEMU is nearly exact                                                                 |
| vexptefp       | 2,640 of 2,674    | Beyond the allowed error of 1/16 for some x from about ±6.7, and far off for large x |
| fres           | 4,293 of 4,376    | QEMU divides exactly, sets XX and FI, and returns 0.5 for 1/0 instead of infinity    |
| frsqrte        | 4,232 of 4,376    | QEMU returns the full-precision value                                                |
| vctuxs, vctsxs | 108 of 5,248      | Mac OS X's denormal handling, see above. QEMU has it right                           |

The architecture allows full-precision estimates, so the actual errors are `vexptefp` and `fres` of 0.
