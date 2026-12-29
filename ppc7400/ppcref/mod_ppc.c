/*
 * Scalar PowerPC instructions whose results differ between processors: the
 * optional estimates, and the cache instructions that write to memory. This is
 * a start, not the whole integer and floating-point instruction set.
 */
#include <string.h>
#include "ppcref.h"

#define X_FORM(op,t,a,b,xo)     (((uint32_t)(op) << 26) | ((uint32_t)(t) << 21) | ((uint32_t)(a) << 16) | ((uint32_t)(b) << 11) | ((uint32_t)(xo) << 1))

/* ---- dcbz, dcba: clear a 32-byte block ---- */

static void gen_dcb(pr_gen *g, const char *name, int xo)
{
	int n;

	if (!pr_begin(g, name, "", X_FORM(31, 0, 5, 9, xo), 0))
		return;
	pr_in(g, PR_GPR, 5)->flags = PR_D_MEMREL;
	pr_in(g, PR_GPR, 9);
	pr_in_mem(g, 0, PR_MEM_SIZE);
	pr_out_mem(g, 0, PR_MEM_SIZE);
	for (n = 0; n < 32; n++)
	{
		pr_rand_bytes(g, g->st.mem, PR_MEM_SIZE);
		g->st.gpr[9] = pr_randn(g, 0x2000) - 0x1000;
		g->st.gpr[5] = g->st.mem_base + pr_randn(g, PR_MEM_SIZE) - g->st.gpr[9];
		pr_case(g);
	}
	pr_end(g);
}

/* ---- fres, frsqrte ---- */

static const uint32_t edges64[] =   /* top halves; the bottom is 0 */
{
	0x00000000, 0x80000000, 0x3ff00000, 0xbff00000, 0x40000000, 0x3fe00000,
	0x7ff00000, 0xfff00000, 0x7ff80000, 0xfff81234, 0x7ff40000, 0xfff01000,
	0x00080000, 0x80080000, 0x00100000, 0x80100000, 0x7fefffff, 0xffefffff,
	0x36a00000, 0x38100000, 0x47efffff, 0x47f00000, 0xc7f00000, 0x380fffff
};

static void gen_festimate(pr_gen *g, const char *name, int op, int xo, int est)
{
	int v, i, count, nedges = (int)(sizeof(edges64) / sizeof(edges64[0]));
	uint32_t hi, lo;

	for (v = 0; v < 2; v++)
	{
		if (!pr_begin(g, name, v ? "table sweep" : "", X_FORM(op, 3, 0, 4, xo), 0))
			continue;
		pr_in(g, PR_FPR, 4);
		pr_in(g, PR_FPSCR, 0);
		pr_out(g, PR_FPR, 3)->est = (uint8_t)est;
		pr_out(g, PR_FPSCR, 0);
		count = v ? 4096 : nedges + (int)g->nrandom;
		for (i = 0; i < count; i++)
		{
			lo = 0;
			if (v)          /* two binades, 2048 steps each */
				hi = 0x3fe00000u + ((uint32_t)i << 9);
			else if (i < nedges)
				hi = edges64[i];
			else
			{
				hi = pr_rand(g);
				lo = pr_rand(g);
				if (pr_randn(g, 4))     /* mostly within single range */
					hi = (hi & 0x800fffffu) | ((900 + pr_randn(g, 240)) << 20);
			}
			pr_put32(g->st.fpr[4], hi);
			pr_put32(g->st.fpr[4] + 4, lo);
			g->st.fpscr = 0;
			pr_case(g);
		}
		pr_end(g);
	}
}

static void generate(pr_gen *g)
{
	gen_dcb(g, "dcbz", 1014);
	gen_dcb(g, "dcba", 758);
	gen_festimate(g, "fres", 59, 24, PR_EST_F64_REL8);
	gen_festimate(g, "frsqrte", 63, 26, PR_EST_F64_REL5);
}

const pr_module pr_mod_ppc =
{
	"ppc", "scalar instructions that differ between CPUs", PR_CAP_BASE | PR_CAP_FPU, 0, generate
};
