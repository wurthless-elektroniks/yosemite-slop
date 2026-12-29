# Estimate instructions of the 7400

All of this is **[H]** unless tagged otherwise. [ppcref/est7400.c](ppcref/est7400.c) implements it and holds the tables.
It matches every estimate case in both recordings, except for one that ended in a signal from the OS.

| Instruction | Method                                               | Input bits used      | Worst error     |
|-------------|------------------------------------------------------|----------------------|-----------------|
| vrefp       | 32 segments, linear interpolation                    | 14 of the mantissa   | 1/5166 relative |
| vrsqrtefp   | 2 x 16 segments, linear interpolation                | 14, and exponent odd | 1/5105 relative |
| vlogefp     | 32 segments, slope 1 or 1/2                          | 12 of the mantissa   | 1/42 absolute   |
| vexptefp    | 32 segments, slope 1 or 1/2                          | 15 after the point   | 1/38 relative   |
| fres        | exact reciprocal, truncated to 12 bits, then rounded | all                  | 1/2049 relative |
| frsqrte     | 2 x 16 constants, no interpolation                   | 4, and exponent odd  | 1/60 relative   |

"Exponent odd" is bit 0 of the biased exponent field. The estimate for 1.0 isn't always 1.0:

| Instruction | Estimate for 1.0 |
|-------------|------------------|
| vrefp       | 0x3F7FF800       |
| vrsqrtefp   | 0x3F7FF400       |
| fres        | 1.0              |
| frsqrte     | 0.984375         |

## vrefp

With `e` the exponent field and `m` the 23-bit mantissa:

    s = m >> 18                     segment
    t = (m & 0x3FFFF) >> 9          position in it, 9 bits
    significand = base[s] - slope[s] * t
    exponent    = 253 - e

The table is the one that Dolphin has for `fres` on Gekko, a 750 derivative. Gekko uses one more bit of `t`.

2^126 gives exactly 2^-126, in both modes, although the table would give a denormal there.

## vrsqrtefp

    s = (e & 1) << 4 | m >> 19
    t = (m & 0x7FFFF) >> 9          10 bits
    significand = (base[s] - slope[s] * t) / 4, rounded to nearest even
    exponent    = (380 - e - (e & 1)) / 2

The table is the one that Dolphin has for `frsqrte` on Gekko.

## vlogefp

Fixed point with 12 fraction bits. The result always fits a float exactly.

    s = m >> 18
    t = (m >> 11) & 127             halved in segments 24, 25, 29 and 30
    result = ((e - 127) * 4096 + base[s] * 64 + t) / 4096

## vexptefp

    x is truncated to 15 fraction bits, negated if negative, then rounded down to 12
    n = integer part, f = 12 fraction bits
    s = f >> 7
    t = f & 127                     halved in segments 0-3, + 64 if f >= 4032
    result = 2^n * (1 + (base[s] * 64 + t) / 4096)

Truncating before negating matters: a negative operand is not simply rounded down.

## fres

There is no table. The result is 1/x truncated to 12 significant bits, which then goes through ordinary rounding to single
precision. So it follows FPSCR[RN], and denormal results are rounded correctly from those 12 bits.

- FPSCR[XX,FI] are only set if that rounding is inexact, not because the result is an estimate. FR is set too if it
  rounded up.
- **Overflow** (1/x is 2^128 or more) gives infinity or the largest single, depending on RN, with OX, XX and FI set.
- **NI = 1:** results below 2^-126 become 0, with UX, XX and FI set.
- **OE or UE set:** the exponent is adjusted by 192 instead, as the architecture says.
- A QNaN operand has its low 29 bits cleared.

## frsqrte

The result is constant over each 1/16 of a binade, with 7 fraction bits. Double denormals are normalised first. XX and FI
are never set, and RN has no effect.

## Special values

| Operand          | vrefp            | vrsqrtefp        | vlogefp          | vexptefp   |
|------------------|------------------|------------------|------------------|------------|
| +0, -0           | +inf, -inf       | +inf, -inf       | -inf             | 1.0        |
| +inf             | +0               | +0               | +inf             | +inf       |
| -inf             | -0               | QNaN             | QNaN             | +0         |
| other negative   | (normal)         | QNaN             | QNaN             | (normal)   |
| QNaN             | unchanged        | unchanged        | unchanged        | unchanged  |
| SNaN             | made quiet       | made quiet       | made quiet       | made quiet |
| denormal, NJ = 1 | as 0             | as 0             | as 0             | 1.0        |
| denormal, NJ = 0 | assist exception | assist exception | assist exception | 1.0        |

The QNaN is 0x7FC00000. With NJ = 1, denormal results are 0 with the right sign.

`fres` and `frsqrte` in FPSCR terms, starting from 0:

| Operand | fres result | FPSCR      | frsqrte result | FPSCR      |
|---------|-------------|------------|----------------|------------|
| +0      | +inf        | 0x84005000 | +inf           | 0x84005000 |
| -0      | -inf        | 0x84009000 | -inf           | 0x84009000 |
| +inf    | +0          | 0x00002000 | +0             | 0x00002000 |
| -inf    | -0          | 0x00012000 | QNaN           | 0xA0011200 |
| -1.0    | -1.0        | 0x00008000 | QNaN           | 0xA0011200 |
| QNaN    | QNaN        | 0x00011000 | QNaN           | 0x00011000 |
| SNaN    | QNaN        | 0xA1011000 | QNaN           | 0xA1011000 |
| 1.0     | 1.0         | 0x00004000 | 0.984375       | 0x00004000 |

If the matching exception is enabled (VE for invalid operations, ZE for zero), the result isn't written and FPRF stays as
it was.
