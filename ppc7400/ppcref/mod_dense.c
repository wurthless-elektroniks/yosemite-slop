/*
 * Dense coverage of the estimate instructions, and of denormals in Java mode.
 *
 * The altivec and ppc modules sample these. This one runs every value of the
 * input bits that a 7400 looks at, with random bits below them, which is what it
 * takes to prove that an implementation such as est7400.c is exact.
 */
#include <string.h>
#include "ppcref.h"

/* ---- vector: values are queued up and run four at a time ---- */

typedef struct queue
{
	pr_gen *g;
	int     lane;
} queue;

static void put(queue *q, uint32_t v)
{
	pr_put32(q->g->st.vr[1] + q->lane * 4, v);
	if (++q->lane == 4)
	{
		pr_case(q->g);
		q->lane = 0;
	}
}

static int begin(queue *q, pr_gen *g, const char *name, const char *variant, uint32_t insn, int java, int est)
{
	char full[PR_NAME_LEN];

	strcpy(full, variant);
	strcat(full, java ? " (Java)" : " (non-Java)");
	if (!pr_begin(g, name, full, insn, java ? PR_G_JAVA : 0))
		return 0;
	pr_in(g, PR_VR, 1);
	pr_in(g, PR_VSCR, 0);
	pr_out(g, PR_VR, 2)->est = (uint8_t)est;
	pr_out(g, PR_VSCR, 0);
	g->st.vscr = java ? 0 : PR_VSCR_NJ;
	q->g = g;
	q->lane = 0;
	return 1;
}

/* A denormal, with all lengths equally likely. */
static uint32_t denormal(pr_gen *g)
{
	int bit = (int)pr_randn(g, 23);

	return (1u << bit) | (pr_rand(g) & ((1u << bit) - 1));
}

/* The bits below "bits", which the instruction should ignore. */
static uint32_t below(pr_gen *g, uint32_t i, int bits)
{
	uint32_t mask = (1u << bits) - 1;

	switch (i & 3)
	{
	case 0:  return 0;
	case 1:  return mask;
	default: return pr_rand(g) & mask;
	}
}

#define VX(xo)      ((4u << 26) | (2u << 21) | (1u << 11) | (uint32_t)(xo))

enum { RECIP, RSQRT, LOG };

/* vrefp, vrsqrtefp, vlogefp: the top 14 bits of the mantissa, odd and even exponents */
static void gen_table(pr_gen *g, const char *name, int xo, int kind, int est)
{
	queue q;
	uint32_t i, e, sign;
	int java;

	for (java = 0; java < 2; java++)
	{
		if (begin(&q, g, name, "all mantissas", VX(xo), java, est))
		{
			/* all of them once, and a random quarter in Java mode */
			for (i = 0; i < (java ? 0x2000u : 0x8000u); i++)
			{
				uint32_t k = java ? pr_randn(g, 0x8000) : i;

				e = 2 + pr_randn(g, 250);
				e = (e & ~1u) | (k >> 14);
				sign = (kind == RECIP) ? pr_rand(g) & 0x80000000u : 0;
				put(&q, sign | (e << 23) | ((k & 0x3fff) << 9) | below(g, i, 9));
			}
			pr_end(g);
		}
		if (begin(&q, g, name, "denormal operands", VX(xo), java, est))
		{
			for (i = 0; i < 23; i++)
			{
				put(&q, 1u << i);
				put(&q, (2u << i) - 1);
			}
			for (i = 46; i < (java ? 0x4000u : 0x400u); i++)
			{
				sign = pr_randn(g, (kind == RECIP) ? 2 : 16) ? 0 : 0x80000000u;
				put(&q, sign | denormal(g));
			}
			pr_end(g);
		}
		if (kind == RECIP && begin(&q, g, name, "denormal results", VX(xo), java, est))
		{
			for (i = 0; i < (java ? 0x4000u : 0x1000u); i++)
			{
				/* 2^125 and up, where only the last two binades give denormals */
				e = pr_randn(g, 8) ? 253 + (i & 1) : 252;
				sign = pr_rand(g) & 0x80000000u;
				if (i < 64)
					put(&q, sign | (e << 23) | (i >> 3));
				else if (i < 128)
					put(&q, sign | (e << 23) | (0x7fffffu - (i >> 3)));
				else if (i < 256)
					put(&q, sign | (e << 23) | (1u << pr_randn(g, 23)));
				else
					put(&q, sign | (e << 23) | (pr_rand(g) & 0x7fffffu));
			}
			pr_end(g);
		}
		if (kind == LOG && begin(&q, g, name, "near 1", VX(xo), java, est))
		{
			for (i = 0; i < 0x800; i++)
				put(&q, 0x3f800000u + (i >> 1) * 0x7ffu - 0x100000u + pr_randn(g, 0x400));
			for (i = 0; i < 64; i++)
				put(&q, 0x3f800000u + i - 32);
			pr_end(g);
		}
	}
}

/* n + f / 2^15 as a float, truncated, with random bits below if there is room */
static uint32_t fixed(pr_gen *g, uint32_t v)
{
	uint32_t e = 127 + 8, low = pr_rand(g);

	/* 23 bits: 8 for the integer and 15 for the fraction */
	if (!v)
		return low & 0x37ffffffu;       /* less than 2^-15 */
	for (; !(v & 0x800000u); e--, low <<= 1)
		v = (v << 1) | (low >> 31);
	return (e << 23) | (v & 0x7fffffu);
}

static void gen_exp(pr_gen *g)
{
	queue q;
	uint32_t i, sign, v;
	int java, neg;

	for (java = 0; java < 2; java++)
	{
		for (neg = 0; neg < 2; neg++)
		{
			sign = neg ? 0x80000000u : 0;
			if (!begin(&q, g, "vexptefp", neg ? "all fractions, x < 0" : "all fractions, x > 0", VX(394), java, PR_EST_F32_REL4))
				continue;
			for (i = 0; i < (java ? 0x2000u : 0x8000u); i++)
			{
				v = java ? pr_randn(g, 0x8000) : i;
				put(&q, sign | fixed(g, (pr_randn(g, 126) << 15) + v));
			}
			pr_end(g);
		}
		if (begin(&q, g, "vexptefp", "limits", VX(394), java, PR_EST_F32_REL4))
		{
			/* -125 to -151, where the results are denormal */
			for (i = 0; i < (java ? 0x4000u : 0x1000u); i++)
				put(&q, 0x80000000u | fixed(g, (125u << 15) + pr_randn(g, 26u << 15)));
			/* around every integer there */
			for (i = 125; i <= 151; i++)
				for (v = 0; v < 16; v++)
					put(&q, 0x80000000u | fixed(g, (i << 15) + v - 8));
			for (i = 0; i < 0x200; i++)
				put(&q, fixed(g, (126u << 15) + pr_randn(g, 3u << 15)));
			/* small operands, of both signs */
			for (i = 0; i < 0x400; i++)
				put(&q, (pr_rand(g) & 0x807fffffu) | ((100 + pr_randn(g, 24)) << 23));
			for (i = 0; i < 0x100; i++)
				put(&q, (pr_rand(g) & 0x80000000u) | denormal(g));
			pr_end(g);
		}
	}
}

/*
 * Conversions to integer with a denormal among the operands. A 7400 under
 * Mac OS X treats all four elements differently then.
 */
static void gen_convert(pr_gen *g, const char *name, int xo)
{
	static const int scales[] = { 0, 1, 8, 31 };
	static const char *const variants[] =
	{
		"denormals, scale 0", "denormals, scale 1", "denormals, scale 8", "denormals, scale 31"
	};
	queue q;
	uint32_t e;
	int i, s, lane;

	for (s = 0; s < 4; s++)
	{
		if (!begin(&q, g, name, variants[s], VX(xo) | ((uint32_t)scales[s] << 16), 1, PR_EST_NONE))
			continue;
		for (i = 0; i < 512; i++)
		{
			for (lane = 0; lane < 4; lane++)
			{
				/* always one denormal, and the rest around the interesting sizes */
				if (lane == (i & 3))
				{
					put(&q, (pr_rand(g) & 0x80000000u) | denormal(g));
					continue;
				}
				switch (pr_randn(g, 8))
				{
				case 0:  e = pr_randn(g, 256); break;
				case 1:  e = 255 - pr_randn(g, 36); break;
				default: e = 127 - (uint32_t)scales[s] + pr_randn(g, 36) - 2; break;
				}
				put(&q, (pr_rand(g) & 0x807fffffu) | (e << 23));
			}
		}
		pr_end(g);
	}
}

/* ---- scalar ---- */

static void put64(pr_gen *g, uint32_t hi, uint32_t lo)
{
	pr_put32(g->st.fpr[4], hi);
	pr_put32(g->st.fpr[4] + 4, lo);
	pr_case(g);
}

static int begin64(pr_gen *g, const char *name, const char *variant, uint32_t insn, int est)
{
	if (!pr_begin(g, name, variant, insn, 0))
		return 0;
	pr_in(g, PR_FPR, 4);
	pr_in(g, PR_FPSCR, 0);
	pr_out(g, PR_FPR, 3)->est = (uint8_t)est;
	pr_out(g, PR_FPSCR, 0);
	g->st.fpscr = 0;
	return 1;
}

/*
 * The operands where rounding modes, non-IEEE mode and enabled exceptions could
 * matter. Enabled exceptions only trap if the OS set MSR[FE0,FE1], but they
 * always decide whether the result is written.
 */
static void gen_control(pr_gen *g, const char *name, uint32_t insn, int est)
{
	static const uint32_t controls[] =
	{
		0x00000001, 0x00000002, 0x00000003, 0x00000004,             /* RN, NI */
		0x00000080, 0x00000040, 0x00000020, 0x00000010, 0x00000008, /* VE OE UE ZE XE */
		0xffffffff                                                  /* sticky bits set */
	};
	static const uint32_t ops[][2] =
	{
		{ 0x3ff00000, 0 }, { 0x3ff80000, 1 }, { 0x40080000, 0 }, { 0xc0080000, 0 },
		{ 0x00000000, 0 }, { 0x80000000, 0 }, { 0x7ff00000, 0 }, { 0xfff00000, 0 },
		{ 0x7ff80000, 0 }, { 0x7ff40000, 0 }, { 0x00000000, 1 }, { 0x00080000, 0 },
		{ 0x37e00000, 0 }, { 0x37f00000, 0 }, { 0x37f00000, 1 }, { 0xb7e80000, 0 },
		{ 0x47d00000, 0 }, { 0x47d80000, 0 }, { 0x47e00000, 0 }, { 0x47e80000, 0 },
		{ 0x47f00000, 0 }, { 0xc7f80000, 0 }, { 0x48400000, 0 }, { 0xc8480000, 0 },
		{ 0x49300000, 0 }, { 0x49380000, 0 }, { 0x49400000, 0 }, { 0xc9480000, 0 },
		{ 0x49500000, 0 }, { 0x49600000, 0 }, { 0x7fe00000, 0 }, { 0xffefffff, 0xffffffff }
	};
	size_t c, i;

	if (!begin64(g, name, "FPSCR control bits", insn, est))
		return;
	for (c = 0; c < sizeof(controls) / sizeof(controls[0]); c++)
		for (i = 0; i < sizeof(ops) / sizeof(ops[0]); i++)
		{
			/* sticky exceptions, but no enables, and nothing in FEX and VX */
			g->st.fpscr = (controls[c] == 0xffffffff) ? 0x9e000000u : controls[c];
			put64(g, ops[i][0], ops[i][1]);
		}
	pr_end(g);
}

static void gen_fres(pr_gen *g)
{
	const uint32_t insn = (59u << 26) | (3u << 21) | (4u << 11) | (24u << 1);
	uint32_t i, k, hi, lo, r, bit;
	int j;

	if (begin64(g, "fres", "steps", insn, PR_EST_F64_REL8))
	{
		/*
		 * 1/x with 12 significant bits steps down just above x = 4096/k. Run
		 * the last double up to that point, the next one, and the next float.
		 */
		for (k = 2048; k < 4096; k++)
		{
			hi = 0;
			lo = 0;
			r = 4096;
			for (j = 52; j >= 0; j--)
			{
				bit = (r >= k);
				if (bit)
					r -= k;
				r <<= 1;
				if (j >= 32)
					hi |= bit << (j - 32);
				else
					lo |= bit << j;
			}
			/* k = 2048 gives exactly 2.0, which is 1.111... here and up from there */
			if (k == 2048)
			{
				put64(g, 0x3fffffff, 0xffffffff);
				put64(g, 0x40000000, 0);
				put64(g, 0x40000000, 1);
				continue;
			}
			hi = 0x3ff00000u | (hi & 0xfffffu);
			put64(g, hi, lo);
			put64(g, hi + (lo == 0xffffffffu), lo + 1);
			put64(g, hi + (lo >= 0xe0000000u), (lo & 0xe0000000u) + 0x20000000u);
		}
		pr_end(g);
	}
	if (begin64(g, "fres", "denormal results", insn, PR_EST_F64_REL8))
	{
		for (i = 0; i < 4096; i++)
		{
			/* 2^124 to 2^153, and every power of two there */
			hi = (pr_rand(g) & 0x80000000u) | ((1023 + 124 + i % 30) << 20);
			lo = 0;
			if (i >= 60)
			{
				hi |= pr_rand(g) & 0xfffffu;
				lo = pr_rand(g);
			}
			else if (i >= 30)
				lo = 1;
			put64(g, hi, lo);
		}
		pr_end(g);
	}
	if (begin64(g, "fres", "all exponents", insn, PR_EST_F64_REL8))
	{
		for (i = 0; i < 2048; i++)
			put64(g, (pr_rand(g) & 0x800fffffu) | (i << 20), pr_rand(g));
		pr_end(g);
	}
	gen_control(g, "fres", insn, PR_EST_F64_REL8);
}

static void gen_frsqrte(pr_gen *g)
{
	const uint32_t insn = (63u << 26) | (3u << 21) | (4u << 11) | (26u << 1);
	uint32_t i, k, hi, lo;

	if (begin64(g, "frsqrte", "table entries", insn, PR_EST_F64_REL5))
	{
		/* 128 values of each entry, the first and last among them */
		for (i = 0; i < 4096; i++)
		{
			k = i & 31;
			hi = pr_rand(g) & 0xffffu;
			lo = pr_rand(g);
			if (i < 32)
				hi = lo = 0;
			else if (i < 64)
			{
				hi = 0xffffu;
				lo = 0xffffffffu;
			}
			hi |= ((k & 15) << 16) | ((2 * (1 + pr_randn(g, 1022)) + (k >> 4)) << 20);
			put64(g, hi, lo);
		}
		pr_end(g);
	}
	if (begin64(g, "frsqrte", "denormal operands", insn, PR_EST_F64_REL5))
	{
		for (i = 0; i < 1024; i++)
		{
			k = (i < 104) ? i % 52 : pr_randn(g, 52);
			hi = (k >= 32) ? 1u << (k - 32) : 0;
			lo = (k >= 32) ? 0 : 1u << k;
			if (i >= 52)
			{
				hi |= pr_rand(g) & (hi ? hi - 1 : 0);
				lo |= pr_rand(g) & (hi ? 0xffffffffu : lo - 1);
			}
			put64(g, hi, lo);
		}
		pr_end(g);
	}
	gen_control(g, "frsqrte", insn, PR_EST_F64_REL5);
}

static void generate(pr_gen *g)
{
	gen_table(g, "vrefp", 266, RECIP, PR_EST_F32_REL12);
	gen_table(g, "vrsqrtefp", 330, RSQRT, PR_EST_F32_REL12);
	gen_table(g, "vlogefp", 458, LOG, PR_EST_F32_ABS5);
	gen_exp(g);
	gen_convert(g, "vctuxs", 906);
	gen_convert(g, "vctsxs", 970);
	gen_fres(g);
	gen_frsqrte(g);
}

const pr_module pr_mod_dense =
{
	"dense", "estimates and Java-mode denormals, exhaustively",
	PR_CAP_BASE | PR_CAP_FPU | PR_CAP_ALTIVEC, 1, generate
};
