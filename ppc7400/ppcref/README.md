# ppcref

Records what PowerPC instructions do on a real CPU, and checks other CPUs or
emulators against the recording. It covers all 162 AltiVec instructions, and
other instruction sets can be added as modules.

## Building

    make

This needs only gcc, on Mac OS X 10.4 PPC (Xcode 2.x) or on any other system
that should compare against an emulator. No AltiVec compiler flags are needed.

Without a compiler on the Mac, build it on Linux instead:

    make -C tiger

This makes a Mac OS X 10.4 PPC executable, `tiger/ppcref`. It needs gcc for
powerpc-linux-gnu and Python 3, but not Apple's SDK: the program is statically
linked and uses system calls directly. It is meant for 10.4 only.

## Capturing on hardware

    ./ppcref capture g4.ref -note "Power Mac G4, 7400"
    ./ppcref compare g4.ref

The second command replays the recording on the same machine and must report 0
failures. `-n 4096` records more random cases, `-m` and `-i` select modules and
instructions (`-i "vadd*"`), and `./ppcref list` shows what there is.

| Module      | Tests                                               | Runs by default |
|-------------|-----------------------------------------------------|-----------------|
| ppc         | dcbz, dcba, fres, frsqrte                           | yes             |
| altivec     | all AltiVec instructions                            | yes             |
| altivec-rsv | AltiVec encodings that are not assigned to anything | with -m only    |
| dense       | Estimates and Java-mode denormals, exhaustively     | with -m only    |

## Comparing an emulator

There are two ways:

- **Inside the emulated machine:** run the same program there, in compare mode.
- **Directly:** connect the emulator in `backend_emu.c`, and run ppcref on the
  host. That file is only roughed in: it knows the estimates and four other
  instructions, and explains what to replace. Instructions it does not know count as unimplemented, not
  as failures.

An emulator with its own build system can link everything except `main.c`,
define a `pr_backend` and call `pr_compare()`.

By default everything the architecture defines must match exactly.

| Option    | Effect                                                            |
|-----------|-------------------------------------------------------------------|
| -strict   | Also compares undefined results, such as the other bytes of lvebx |
| -loose    | Accepts estimates that are within the architecture's tolerance    |
| -noassist | Skips cases where the hardware raised an AltiVec assist           |

Each test also checks that nothing except the instruction's outputs changed.

## Things to know about the results

- **Java mode and denormals:** the 7400 does not finish most of these itself. It
  raises an AltiVec assist exception (vector 0x1600), and the OS makes up the
  result. ppcref can only see what the OS leaves behind, so in groups marked
  "(Java)", results that involve denormals are those of Mac OS X 10.4.11:
  - Mostly correct IEEE results, with VSCR[NJ] unchanged.
  - `vctuxs` and `vctsxs` never set VSCR[SAT] if any source element is a
    denormal, and positive values that are too large for a float after scaling
    become 0. So do negative ones for `vctsxs`.
  - `vrsqrtefp` returns the product of two estimates.

  To emulate a whole machine, raise the exception and let the guest OS do this.
  To emulate programs only, copy these results. Table 7-7 of the MPC7410 manual
  lists what traps.
- **"AltiVec assist" as an outcome** means that VSCR[NJ] turned itself on, which
  is what a kernel does that handles the exception by leaving Java mode.
- **`denormal_ticks`** in the header shows it. It gives the shortest time for
  three cases of each instruction: a normal operand, a denormal in non-Java mode,
  and a denormal in Java mode. On a 400 MHz 7400, those are 12, 12 and about 40
  ticks where the exception is raised.
- **Enabled FPU exceptions:** the "FPSCR control bits" groups set the enable bits
  in FPSCR. Mac OS X delivers a signal for the first one, and then keeps them
  masked, so only one case ends in a floating-point exception.
- **Estimates** (vrefp, vrsqrtefp, vexptefp, vlogefp, fres, frsqrte) differ
  between CPU models. `est7400.c` reproduces those of the 7400 bit for bit. It
  has no dependencies, so an emulator can use it as is.
- **User mode only:** ppcref cannot test privileged instructions, exceptions
  as such, or MSR[VEC].

## Adding an instruction set

1. Write a `mod_NAME.c` with a `generate()` function that lists the encodings
   and fills in the inputs. The comments in `ppcref.h` show how, and
   `mod_ppc.c` is the shortest example.
2. Add it to `registry.c` and to `OBJS` in the `Makefile`.

Instructions are raw 32-bit words, so the assembler does not have to know them.
Comparing needs no changes, because recordings contain the inputs and describe
their own operands.

If the instructions use registers that the native backend does not load yet,
`backend_ppc.c` needs them too. VMX128 is such a case: the machine state, the
file format and compare already handle 128 vector registers, but the native
backend loads 32, and it would have to be ported to a system that runs on the
Xbox 360.

## Files

| File          | Contents                                          |
|---------------|---------------------------------------------------|
| ppcref.h      | Interface for modules, backends and host programs |
| core.c        | Capture, compare, dump and list                   |
| state.c       | Machine state, random numbers, test values        |
| reffile.c     | Reference files, described in FORMAT.md           |
| backend_ppc.c | Runs instructions on the PowerPC it is running on |
| backend_emu.c | Rough-in for an emulator                          |
| est7400.c, .h | The 7400's estimate instructions, exact           |
| mod_*.c       | The modules                                       |
| registry.c    | List of modules and backends                      |
| main.c        | Command line                                      |
| tiger/        | Building for Mac OS X 10.4 without Apple's tools  |
