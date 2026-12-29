/*
 * Emulator backend: the place to connect an emulator.
 *
 * ROUGHED IN. emu_step() below only knows four simple instructions and the
 * estimates of est7400.c. Everything else reports PR_UNIMPL, which compare
 * counts separately from failures, so an emulator can be brought up gradually.
 *
 * To connect a real one, replace emu_step() with code that
 *   1. copies *st into the emulator's registers and test memory,
 *   2. puts the instruction word where the emulator will fetch it and runs
 *      exactly one instruction (a JIT needs its cached code invalidated),
 *   3. copies everything back and returns PR_TRAP_NONE, or the PR_TRAP_ code
 *      for the exception that was raised.
 * Then set the fields in emu_init() to match. A C++ emulator can instead link
 * everything except main.c, define its own pr_backend and call pr_compare().
 *
 * Byte order: vr[], fpr[] and mem[] are in PowerPC order, leftmost byte first.
 * On a little-endian host, use pr_get() and pr_put() for the elements. The
 * other registers are ordinary integers.
 *
 * On an assist (vector 0x1600), return PR_TRAP_ASSIST. The results are then not
 * looked at, unless PR_CAP_OS_ASSIST is set.
 */
#include "ppcref.h"
#include "est7400.h"

#define VD(w)   (((w) >> 21) & 31)
#define VA(w)   (((w) >> 16) & 31)
#define VB(w)   (((w) >> 11) & 31)

/* vD,vB: one of the vector estimates */
static void vector_estimate(pr_state *st, uint32_t w, uint32_t (*fn)(uint32_t, int))
{
	const uint8_t *b = st->vr[VB(w)];
	uint8_t *d = st->vr[VD(w)];
	int i, nj = (st->vscr & PR_VSCR_NJ) != 0;

	for (i = 0; i < 4; i++)
		pr_put32(d + i * 4, fn(pr_get32(b + i * 4), nj));
}

/* frD,frB: one of the scalar estimates */
static void scalar_estimate(pr_state *st, uint32_t w, void (*fn)(uint64_t *, uint64_t, uint32_t *))
{
	const uint8_t *b = st->fpr[VB(w)];
	uint8_t *d = st->fpr[VD(w)];
	uint64_t r = ((uint64_t)pr_get32(d) << 32) | pr_get32(d + 4);

	fn(&r, ((uint64_t)pr_get32(b) << 32) | pr_get32(b + 4), &st->fpscr);
	pr_put32(d, (uint32_t)(r >> 32));
	pr_put32(d + 4, (uint32_t)r);
}

static int emu_step(pr_state *st, uint32_t w)
{
	const uint8_t *a = st->vr[VA(w)];
	const uint8_t *b = st->vr[VB(w)];
	uint8_t d[16];
	uint32_t sum;
	int i;

	if ((w & 0xfc1f07ffu) == 0xec000030u)
	{
		scalar_estimate(st, w, est7400_fres);
		return PR_TRAP_NONE;
	}
	if ((w & 0xfc1f07ffu) == 0xfc000034u)
	{
		scalar_estimate(st, w, est7400_frsqrte);
		return PR_TRAP_NONE;
	}
	if ((w >> 26) != 4)
		return PR_UNIMPL;
	switch (w & 0x7ff)
	{
	case 0:         /* vaddubm */
		for (i = 0; i < 16; i++)
			d[i] = (uint8_t)(a[i] + b[i]);
		break;
	case 128:       /* vadduwm */
		for (i = 0; i < 4; i++)
			pr_put(d, PR_E32, i, pr_get(a, PR_E32, i) + pr_get(b, PR_E32, i));
		break;
	case 512:       /* vaddubs */
		for (i = 0; i < 16; i++)
		{
			sum = (uint32_t)a[i] + b[i];
			if (sum > 0xff)
			{
				sum = 0xff;
				st->vscr |= PR_VSCR_SAT;
			}
			d[i] = (uint8_t)sum;
		}
		break;
	case 266:
		vector_estimate(st, w, est7400_vrefp);
		return PR_TRAP_NONE;
	case 330:
		vector_estimate(st, w, est7400_vrsqrtefp);
		return PR_TRAP_NONE;
	case 394:
		vector_estimate(st, w, est7400_vexptefp);
		return PR_TRAP_NONE;
	case 458:
		vector_estimate(st, w, est7400_vlogefp);
		return PR_TRAP_NONE;
	case 1028:      /* vand */
		for (i = 0; i < 16; i++)
			d[i] = a[i] & b[i];
		break;
	default:
		return PR_UNIMPL;
	}
	for (i = 0; i < 16; i++)
		st->vr[VD(w)][i] = d[i];
	return PR_TRAP_NONE;
}

static int emu_run(pr_backend *be, pr_state *st, const uint32_t *insn, int ninsn)
{
	int i, trap;

	(void)be;
	for (i = 0; i < ninsn; i++)
	{
		trap = emu_step(st, insn[i]);
		if (trap != PR_TRAP_NONE)
			return trap;
	}
	return PR_TRAP_NONE;
}

static int emu_init(pr_backend *be)
{
	be->caps = PR_CAP_BASE | PR_CAP_FPU | PR_CAP_ALTIVEC;
	be->mem_base = 0x00100000;      /* where the emulated CPU sees mem[0] */
	be->num_vr = 32;
	be->gpr_mask = 0xffffffffu;
	be->fpr_mask = 0xffffffffu;
	return 0;
}

pr_backend pr_backend_emu =
{
	"emu", "emulator (rough-in, see backend_emu.c)", emu_init, emu_run, NULL, 0, 0, 0, 0, 0
};
