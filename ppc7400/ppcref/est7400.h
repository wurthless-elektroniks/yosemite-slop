/*
 * The estimate instructions of the PowerPC 7400 (G4), bit for bit.
 *
 * Integer arithmetic only, so the results do not depend on the host. Arguments
 * and results are the raw bits of floats (vector) or doubles (scalar).
 */
#ifndef EST7400_H
#define EST7400_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * One element. nj is VSCR[NJ]: nonzero for non-Java mode.
 *
 * With nj = 0, denormals give what a program sees on Mac OS X 10.4. The CPU
 * itself raises an AltiVec assist exception (vector 0x1600) for those, and the
 * kernel makes up the result. An emulator of the whole machine should raise that
 * instead, and leave the rest to the kernel it runs.
 */
uint32_t est7400_vrefp(uint32_t x, int nj);
uint32_t est7400_vrsqrtefp(uint32_t x, int nj);
uint32_t est7400_vlogefp(uint32_t x, int nj);
uint32_t est7400_vexptefp(uint32_t x, int nj);

/*
 * These do everything that the instruction does to frD and FPSCR. If an enabled
 * invalid operation or division by zero suppresses the result, *frd is left alone.
 * The caller still has to update CR1 for the record forms, and take a program
 * exception if FPSCR[FEX] is set and MSR[FE0,FE1] allow it.
 */
void est7400_fres(uint64_t *frd, uint64_t frb, uint32_t *fpscr);
void est7400_frsqrte(uint64_t *frd, uint64_t frb, uint32_t *fpscr);

#ifdef __cplusplus
}
#endif

#endif
