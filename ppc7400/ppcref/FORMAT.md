# Reference file format, version 1

All integers are big-endian. The file starts with the magic `PPRF` and a 32-bit
version (1), followed by blocks:

| Field  | Size   | Contents                                 |
|--------|--------|------------------------------------------|
| tag    | 4      | `INFO`, `GRUP` or `END!`                 |
| length | 4      | Bytes of data                            |
| crc    | 4      | CRC-32 of the data (as used by zip)      |
| data   | length | See below                                |

- **INFO** comes first: text, one `key=value` per line.
- **GRUP** is one instruction encoding with all its cases.
- **END!** comes last: the number of groups and of cases, 32 bits each.

## GRUP

| Field        | Size            | Contents                                    |
|--------------|-----------------|---------------------------------------------|
| module       | 1 + n           | Length, then text                           |
| name         | 1 + n           | Mnemonic, the same way                      |
| variant      | 1 + n           | What sets this group apart, the same way    |
| flags        | 4               | 1 Java mode, 2 undefined, 4 reserved        |
| cases        | 4               | Number of cases                             |
| ninsn        | 1               | Number of instruction words, 1-4            |
| nin, nout    | 1 each          | Number of input and output operands         |
| instructions | 4 * ninsn       | Opcodes                                     |
| operands     | see below       | Inputs, then outputs                        |
| case data    | cases * size    | See below                                   |

Each operand:

| Field  | Size | Contents                                                       |
|--------|------|----------------------------------------------------------------|
| class  | 1    | 1 VR, 2 GPR, 3 FPR, 4 CR, 5 XER, 6 VSCR, 7 FPSCR, 8 memory     |
| number | 1    | Register number, 0-127                                         |
| flags  | 1    | 1: the GPR holds an offset from the start of test memory       |
| est    | 1    | Kind of estimate (`PR_EST_` in ppcref.h), 0 for exact results  |
| offset | 2    | Memory only: position within the 256 bytes of test memory      |
| length | 2    | Memory only: size                                              |
| mask   | size | Outputs only: 1 for every bit that the architecture defines    |

A VR takes 16 bytes, an FPR 8, memory its length, and everything else 4. Test
memory is aligned to 128 bytes.

Each case is the values of all inputs, a 32-bit trap code, and the values of all
outputs. Outputs are only meaningful for trap codes 0 and 6.

| Trap code | Meaning                  |
|-----------|--------------------------|
| 0         | None                     |
| 1         | Illegal instruction      |
| 2         | Access violation         |
| 3         | Bus error                |
| 4         | Floating-point exception |
| 5         | Trap                     |
| 6         | AltiVec assist           |
