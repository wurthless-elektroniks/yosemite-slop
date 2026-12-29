/* AltiVec: every instruction in the AltiVec PEM (ALTIVECPEM Rev. 3). */
#include <stdio.h>
#include <string.h>
#include "ppcref.h"

/* How the operands are encoded, and so how the cases are made. */
enum
{
	F_AB,       /* vD,vA,vB */
	F_B,        /* vD,vB */
	F_CMP,      /* vD,vA,vB with Rc */
	F_ABC,      /* vD,vA,vB,vC */
	F_SLDOI,    /* vD,vA,vB,SH */
	F_SPLT,     /* vD,vB,UIMM selecting an element */
	F_SPLTI,    /* vD,SIMM */
	F_CVT,      /* vD,vB,UIMM scale */
	F_BITSHIFT, /* vsl, vsr: needs the same count in every byte */
	F_MFVSCR,
	F_MTVSCR,
	F_LVS,      /* lvsl, lvsr */
	F_LOAD,
	F_STORE,
	F_DST,
	F_DSS
};

typedef struct op
{
	const char *name;
	uint8_t     form;
	uint16_t    xo;
	uint8_t     ea, eb, ec; /* element types of the sources */
	uint8_t     arg;        /* element size for F_LOAD/F_STORE/F_SPLT, estimate kind for F_B */
} op;

#define B8  PR_E8
#define H16 PR_E16
#define W32 PR_E32
#define FP  PR_EF32

static const op ops[] =
{
	/* integer add and subtract */
	{ "vaddubm", F_AB, 0, B8, B8 },      { "vadduhm", F_AB, 64, H16, H16 },   { "vadduwm", F_AB, 128, W32, W32 },
	{ "vaddubs", F_AB, 512, B8, B8 },    { "vadduhs", F_AB, 576, H16, H16 },  { "vadduws", F_AB, 640, W32, W32 },
	{ "vaddsbs", F_AB, 768, B8, B8 },    { "vaddshs", F_AB, 832, H16, H16 },  { "vaddsws", F_AB, 896, W32, W32 },
	{ "vaddcuw", F_AB, 384, W32, W32 },
	{ "vsububm", F_AB, 1024, B8, B8 },   { "vsubuhm", F_AB, 1088, H16, H16 }, { "vsubuwm", F_AB, 1152, W32, W32 },
	{ "vsububs", F_AB, 1536, B8, B8 },   { "vsubuhs", F_AB, 1600, H16, H16 }, { "vsubuws", F_AB, 1664, W32, W32 },
	{ "vsubsbs", F_AB, 1792, B8, B8 },   { "vsubshs", F_AB, 1856, H16, H16 }, { "vsubsws", F_AB, 1920, W32, W32 },
	{ "vsubcuw", F_AB, 1408, W32, W32 },

	/* average, maximum, minimum */
	{ "vavgub", F_AB, 1026, B8, B8 },    { "vavguh", F_AB, 1090, H16, H16 },  { "vavguw", F_AB, 1154, W32, W32 },
	{ "vavgsb", F_AB, 1282, B8, B8 },    { "vavgsh", F_AB, 1346, H16, H16 },  { "vavgsw", F_AB, 1410, W32, W32 },
	{ "vmaxub", F_AB, 2, B8, B8 },       { "vmaxuh", F_AB, 66, H16, H16 },    { "vmaxuw", F_AB, 130, W32, W32 },
	{ "vmaxsb", F_AB, 258, B8, B8 },     { "vmaxsh", F_AB, 322, H16, H16 },   { "vmaxsw", F_AB, 386, W32, W32 },
	{ "vminub", F_AB, 514, B8, B8 },     { "vminuh", F_AB, 578, H16, H16 },   { "vminuw", F_AB, 642, W32, W32 },
	{ "vminsb", F_AB, 770, B8, B8 },     { "vminsh", F_AB, 834, H16, H16 },   { "vminsw", F_AB, 898, W32, W32 },

	/* multiply and sum across */
	{ "vmuloub", F_AB, 8, B8, B8 },      { "vmulouh", F_AB, 72, H16, H16 },
	{ "vmulosb", F_AB, 264, B8, B8 },    { "vmulosh", F_AB, 328, H16, H16 },
	{ "vmuleub", F_AB, 520, B8, B8 },    { "vmuleuh", F_AB, 584, H16, H16 },
	{ "vmulesb", F_AB, 776, B8, B8 },    { "vmulesh", F_AB, 840, H16, H16 },
	{ "vmhaddshs", F_ABC, 32, H16, H16, H16 },  { "vmhraddshs", F_ABC, 33, H16, H16, H16 },
	{ "vmladduhm", F_ABC, 34, H16, H16, H16 },
	{ "vmsumubm", F_ABC, 36, B8, B8, W32 },     { "vmsummbm", F_ABC, 37, B8, B8, W32 },
	{ "vmsumuhm", F_ABC, 38, H16, H16, W32 },   { "vmsumuhs", F_ABC, 39, H16, H16, W32 },
	{ "vmsumshm", F_ABC, 40, H16, H16, W32 },   { "vmsumshs", F_ABC, 41, H16, H16, W32 },
	{ "vsum4ubs", F_AB, 1544, B8, W32 },        { "vsum4sbs", F_AB, 1800, B8, W32 },
	{ "vsum4shs", F_AB, 1608, H16, W32 },       { "vsum2sws", F_AB, 1672, W32, W32 },
	{ "vsumsws", F_AB, 1928, W32, W32 },

	/* logical, rotate, shift */
	{ "vand", F_AB, 1028, W32, W32 },    { "vandc", F_AB, 1092, W32, W32 },   { "vor", F_AB, 1156, W32, W32 },
	{ "vxor", F_AB, 1220, W32, W32 },    { "vnor", F_AB, 1284, W32, W32 },
	{ "vrlb", F_AB, 4, B8, B8 },         { "vrlh", F_AB, 68, H16, H16 },      { "vrlw", F_AB, 132, W32, W32 },
	{ "vslb", F_AB, 260, B8, B8 },       { "vslh", F_AB, 324, H16, H16 },     { "vslw", F_AB, 388, W32, W32 },
	{ "vsrb", F_AB, 516, B8, B8 },       { "vsrh", F_AB, 580, H16, H16 },     { "vsrw", F_AB, 644, W32, W32 },
	{ "vsrab", F_AB, 772, B8, B8 },      { "vsrah", F_AB, 836, H16, H16 },    { "vsraw", F_AB, 900, W32, W32 },
	{ "vsl", F_BITSHIFT, 452, W32, B8 }, { "vsr", F_BITSHIFT, 708, W32, B8 },
	{ "vslo", F_AB, 1036, W32, B8 },     { "vsro", F_AB, 1100, W32, B8 },
	{ "vsldoi", F_SLDOI, 44, B8, B8 },

	/* permute and format */
	{ "vperm", F_ABC, 43, B8, B8, B8 },  { "vsel", F_ABC, 42, W32, W32, W32 },
	{ "vmrghb", F_AB, 12, B8, B8 },      { "vmrghh", F_AB, 76, H16, H16 },    { "vmrghw", F_AB, 140, W32, W32 },
	{ "vmrglb", F_AB, 268, B8, B8 },     { "vmrglh", F_AB, 332, H16, H16 },   { "vmrglw", F_AB, 396, W32, W32 },
	{ "vpkuhum", F_AB, 14, H16, H16 },   { "vpkuwum", F_AB, 78, W32, W32 },
	{ "vpkuhus", F_AB, 142, H16, H16 },  { "vpkuwus", F_AB, 206, W32, W32 },
	{ "vpkshus", F_AB, 270, H16, H16 },  { "vpkswus", F_AB, 334, W32, W32 },
	{ "vpkshss", F_AB, 398, H16, H16 },  { "vpkswss", F_AB, 462, W32, W32 },
	{ "vpkpx", F_AB, 782, W32, W32 },
	{ "vupkhsb", F_B, 526, 0, B8 },      { "vupkhsh", F_B, 590, 0, H16 },     { "vupkhpx", F_B, 846, 0, PR_EPIX },
	{ "vupklsb", F_B, 654, 0, B8 },      { "vupklsh", F_B, 718, 0, H16 },     { "vupklpx", F_B, 974, 0, PR_EPIX },
	{ "vspltb", F_SPLT, 524, 0, B8, 0, 16 }, { "vsplth", F_SPLT, 588, 0, H16, 0, 8 }, { "vspltw", F_SPLT, 652, 0, W32, 0, 4 },
	{ "vspltisb", F_SPLTI, 780 },        { "vspltish", F_SPLTI, 844 },        { "vspltisw", F_SPLTI, 908 },

	/* integer compare */
	{ "vcmpequb", F_CMP, 6, B8, B8 },    { "vcmpequh", F_CMP, 70, H16, H16 }, { "vcmpequw", F_CMP, 134, W32, W32 },
	{ "vcmpgtub", F_CMP, 518, B8, B8 },  { "vcmpgtuh", F_CMP, 582, H16, H16 },{ "vcmpgtuw", F_CMP, 646, W32, W32 },
	{ "vcmpgtsb", F_CMP, 774, B8, B8 },  { "vcmpgtsh", F_CMP, 838, H16, H16 },{ "vcmpgtsw", F_CMP, 902, W32, W32 },

	/* floating point */
	{ "vaddfp", F_AB, 10, FP, FP },      { "vsubfp", F_AB, 74, FP, FP },
	{ "vmaxfp", F_AB, 1034, FP, FP },    { "vminfp", F_AB, 1098, FP, FP },
	{ "vmaddfp", F_ABC, 46, FP, FP, FP },{ "vnmsubfp", F_ABC, 47, FP, FP, FP },
	{ "vcmpeqfp", F_CMP, 198, FP, FP },  { "vcmpgefp", F_CMP, 454, FP, FP },
	{ "vcmpgtfp", F_CMP, 710, FP, FP },  { "vcmpbfp", F_CMP, 966, FP, FP },
	{ "vrfin", F_B, 522, 0, FP },        { "vrfiz", F_B, 586, 0, FP },
	{ "vrfip", F_B, 650, 0, FP },        { "vrfim", F_B, 714, 0, FP },
	{ "vrefp", F_B, 266, 0, FP, 0, PR_EST_F32_REL12 },
	{ "vrsqrtefp", F_B, 330, 0, FP, 0, PR_EST_F32_REL12 },
	{ "vexptefp", F_B, 394, 0, FP, 0, PR_EST_F32_REL4 },
	{ "vlogefp", F_B, 458, 0, FP, 0, PR_EST_F32_ABS5 },
	{ "vcfux", F_CVT, 778, 0, W32 },     { "vcfsx", F_CVT, 842, 0, W32 },
	{ "vctuxs", F_CVT, 906, 0, PR_ECVT },{ "vctsxs", F_CVT, 970, 0, PR_ECVT },

	/* status and control */
	{ "mfvscr", F_MFVSCR, 1540 },        { "mtvscr", F_MTVSCR, 1604 },

	/* memory */
	{ "lvsl", F_LVS, 6 },                { "lvsr", F_LVS, 38 },
	{ "lvebx", F_LOAD, 7, 0, 0, 0, 1 },  { "lvehx", F_LOAD, 39, 0, 0, 0, 2 }, { "lvewx", F_LOAD, 71, 0, 0, 0, 4 },
	{ "lvx", F_LOAD, 103, 0, 0, 0, 16 }, { "lvxl", F_LOAD, 359, 0, 0, 0, 16 },
	{ "stvebx", F_STORE, 135, 0, 0, 0, 1 }, { "stvehx", F_STORE, 167, 0, 0, 0, 2 }, { "stvewx", F_STORE, 199, 0, 0, 0, 4 },
	{ "stvx", F_STORE, 231, 0, 0, 0, 16 },  { "stvxl", F_STORE, 487, 0, 0, 0, 16 },
	{ "dst", F_DST, 342, 0, 0, 0, 0 },   { "dstt", F_DST, 342, 0, 0, 0, 1 },
	{ "dstst", F_DST, 374, 0, 0, 0, 0 }, { "dststt", F_DST, 374, 0, 0, 0, 1 },
	{ "dss", F_DSS, 822, 0, 0, 0, 0 },   { "dssall", F_DSS, 822, 0, 0, 0, 1 }
};

#define NUM_OPS ((int)(sizeof(ops) / sizeof(ops[0])))

#define VX(xo,d,a,b)    ((4u << 26) | ((uint32_t)(d) << 21) | ((uint32_t)(a) << 16) | ((uint32_t)(b) << 11) | (uint32_t)(xo))
#define VXR(xo,d,a,b)   (VX(xo, d, a, b) | 0x400u)
#define VAF(xo,d,a,b,c) (VX(xo, d, a, b) | ((uint32_t)(c) << 6))
#define X31(xo,d,a,b)   ((31u << 26) | ((uint32_t)(d) << 21) | ((uint32_t)(a) << 16) | ((uint32_t)(b) << 11) | ((uint32_t)(xo) << 1))

/* Register assignments. The first of each set gets the full number of cases. */
typedef struct regs { uint8_t d, a, b, c; const char *what; } regs;

static const regs regs_ab[] =
{
	{ 0, 0, 0, 0, "" },             /* replaced by numbers that vary with the opcode */
	{ 5, 5, 6, 0, "vD=vA" },
	{ 21, 9, 21, 0, "vD=vB" },
	{ 12, 30, 30, 0, "vA=vB" },
	{ 31, 31, 31, 0, "all the same" }
};

static const regs regs_abc[] =
{
	{ 0, 0, 0, 0, "" },
	{ 5, 5, 6, 7, "vD=vA" },
	{ 21, 9, 21, 10, "vD=vB" },
	{ 14, 15, 16, 14, "vD=vC" },
	{ 1, 2, 2, 3, "vA=vB" },
	{ 1, 2, 3, 2, "vA=vC" },
	{ 1, 2, 3, 3, "vB=vC" },
	{ 0, 0, 0, 0, "all the same" }
};

#define ALIAS_CASES 16

/* Different register numbers for every opcode, so that all of them get used. */
static regs pick_regs(int index)
{
	regs r;

	r.d = (uint8_t)((index * 7 + 3) & 31);
	r.a = (uint8_t)((r.d + 5) & 31);
	r.b = (uint8_t)((r.d + 14) & 31);
	r.c = (uint8_t)((r.d + 23) & 31);
	r.what = "";
	return r;
}

static int is_fp(const op *o)
{
	return o->ea == FP || o->eb == FP || o->eb == PR_ECVT;
}

/*
 * VSCR is an input and an output of every group. Floating-point groups run in
 * one mode each; for the others NJ must not matter, so it is random.
 */
static void set_vscr(pr_gen *g, int fp)
{
	uint32_t r = pr_rand(g);
	uint32_t v = (r & 0x700) ? 0 : PR_VSCR_SAT;

	if (fp ? !(g->grp.flags & PR_G_JAVA) : (r & 1))
		v |= PR_VSCR_NJ;
	g->st.vscr = v;
}

static void vscr_operand(pr_gen *g)
{
	pr_in(g, PR_VSCR, 0);
	pr_out(g, PR_VSCR, 0);
}

/* Joins the parts of a variant name. */
static const char *vname(const char *a, const char *b)
{
	static char buf[PR_NAME_LEN];

	sprintf(buf, "%.24s%s%.20s", a, (*a && *b) ? ", " : "", b);
	return buf;
}

/*
 * Fills two source vectors. The first cases walk through every pair of edge
 * values, spread over the elements; edge_pairs() says how many that takes.
 */
static uint32_t edge_pairs(int ea, int eb)
{
	int na, nb, lanes = 16 / pr_elem_size(eb);

	if (pr_elem_size(ea) > pr_elem_size(eb))
		lanes = 16 / pr_elem_size(ea);
	pr_edges(ea, &na);
	pr_edges(eb, &nb);
	return (uint32_t)((na * nb + lanes - 1) / lanes);
}

static void fill_ab(pr_gen *g, const op *o, uint8_t *a, uint8_t *b, uint32_t n)
{
	int na, nb, i, k;
	int la = 16 / pr_elem_size(o->ea), lb = 16 / pr_elem_size(o->eb);
	int lanes = (la < lb) ? la : lb;
	const uint32_t *ta = pr_edges(o->ea, &na), *tb = pr_edges(o->eb, &nb);
	uint32_t x;

	pr_rand_vec(g, a, o->ea);
	pr_rand_vec(g, b, o->eb);

	if (n < edge_pairs(o->ea, o->eb))
	{
		/* wider elements see one value in all the narrow ones they cover */
		for (i = 0; i < la; i++)
		{
			k = (int)(n * (uint32_t)lanes) + i * lanes / la;
			pr_put(a, o->ea, i, ta[(k / nb) % na]);
		}
		for (i = 0; i < lb; i++)
		{
			k = (int)(n * (uint32_t)lanes) + i * lanes / lb;
			pr_put(b, o->eb, i, tb[k % nb]);
		}
		return;
	}
	if (la != lb)
		return;

	/* random numbers rarely meet: make some elements equal, or nearly so */
	for (i = 0; i < la; i++)
	{
		x = pr_get(a, o->ea, i);
		switch (pr_randn(g, 8))
		{
		case 0: pr_put(b, o->eb, i, x); break;
		case 1: pr_put(b, o->eb, i, x + 1); break;
		case 2: pr_put(b, o->eb, i, (o->eb == FP) ? x ^ 0x80000000u : 0u - x); break;
		case 3: pr_put(b, o->eb, i, (o->eb == FP) ? (x ^ 0x80000000u) + pr_randn(g, 4) : ~x); break;
		}
	}
	/* and now and then the whole vector, so that compares see all and none true */
	switch (pr_randn(g, 16))
	{
	case 0:
	case 1:
		memcpy(b, a, 16);
		break;
	case 2:
		memset(b, 0, 16);
		break;
	case 3:     /* the lowest signed value */
		for (i = 0; i < lb; i++)
			pr_put(b, o->eb, i, (o->eb == FP) ? 0xff800000u : (uint32_t)1 << (8 * pr_elem_size(o->eb) - 1));
		break;
	}
}

/* ---- vD,vA,vB and compares ---- */

static void gen_ab(pr_gen *g, const op *o, int index, int rc, int java)
{
	uint8_t a[16], b[16];
	uint32_t n, count;
	int v, fp = is_fp(o);
	regs r;
	char name[PR_NAME_LEN];

	sprintf(name, "%s%s", o->name, rc ? "." : "");
	for (v = 0; v < 5; v++)
	{
		r = v ? regs_ab[v] : pick_regs(index);
		if (!pr_begin(g, name, vname(r.what, fp ? (java ? "Java" : "non-Java") : ""),
				rc ? VXR(o->xo, r.d, r.a, r.b) : VX(o->xo, r.d, r.a, r.b),
				java ? PR_G_JAVA : 0))
			continue;
		pr_in(g, PR_VR, r.a);
		pr_in(g, PR_VR, r.b);
		vscr_operand(g);
		pr_out(g, PR_VR, r.d);
		if (rc)
		{
			pr_in(g, PR_CR, 0);
			pr_out(g, PR_CR, 0);
		}
		count = v ? ALIAS_CASES : edge_pairs(o->ea, o->eb) + g->nrandom;
		for (n = 0; n < count; n++)
		{
			fill_ab(g, o, a, b, v ? 0xffffffffu : n);
			memcpy(g->st.vr[r.a], a, 16);
			memcpy(g->st.vr[r.b], b, 16);
			g->st.cr = pr_rand(g);
			set_vscr(g, fp);
			pr_case(g);
		}
		pr_end(g);
	}
}

/* ---- vD,vA,vB,vC and vsldoi ---- */

/* A few floats whose triples are worth trying exhaustively. */
static const uint32_t fma_edges[] =
{
	0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f800001, 0x7f7fffff,
	0x00800000, 0x80000001, 0x007fffff, 0x7f800000, 0xff800000, 0x7fc00001,
	0xff812345, 0x5f000000, 0x1f800001, 0x40490fdb
};

static void fill_fma(pr_gen *g, uint8_t *a, uint8_t *b, uint8_t *c, uint32_t n)
{
	uint32_t x, y, z;
	int i, e;

	for (i = 0; i < 4; i++)
	{
		if (n < 1024)
		{
			e = (int)(n * 4) + i;
			x = fma_edges[e & 15];
			y = fma_edges[(e >> 4) & 15];
			z = fma_edges[(e >> 8) & 15];
		}
		else
		{
			x = pr_rand_elem(g, FP);
			y = pr_rand_elem(g, FP);
			z = pr_rand_elem(g, FP);
			/* an addend close to the product shows whether it is really fused */
			e = (int)((x >> 23) & 0xff) + (int)((y >> 23) & 0xff) - 127 + (int)pr_randn(g, 5) - 2;
			if (e > 0 && e < 255 && pr_randn(g, 4))
				z = (z & 0x807fffffu) | ((uint32_t)e << 23);
		}
		pr_put32(a + i * 4, x);
		pr_put32(c + i * 4, y);     /* vA * vC + vB */
		pr_put32(b + i * 4, z);
	}
}

static void gen_abc(pr_gen *g, const op *o, int index, int java)
{
	uint8_t a[16], b[16], c[16];
	uint32_t n, count;
	int v, i, fp = is_fp(o);
	regs r;

	for (v = 0; v < 8; v++)
	{
		r = v ? regs_abc[v] : pick_regs(index);
		if (!pr_begin(g, o->name, vname(r.what, fp ? (java ? "Java" : "non-Java") : ""),
				VAF(o->xo, r.d, r.a, r.b, r.c), java ? PR_G_JAVA : 0))
			continue;
		pr_in(g, PR_VR, r.a);
		pr_in(g, PR_VR, r.b);
		pr_in(g, PR_VR, r.c);
		vscr_operand(g);
		pr_out(g, PR_VR, r.d);
		if (v)
			count = ALIAS_CASES;
		else if (fp)
			count = 1024 + g->nrandom;
		else
			count = edge_pairs(o->ea, o->eb) + g->nrandom;
		for (n = 0; n < count; n++)
		{
			if (fp)
				fill_fma(g, a, b, c, v ? 0xffffffffu : n);
			else
			{
				fill_ab(g, o, a, b, v ? 0xffffffffu : n);
				pr_rand_vec(g, c, o->ec);
				if (o->xo == 42 || o->xo == 43)
					pr_rand_bytes(g, c, 16);
				else if (!pr_randn(g, 3))
					for (i = 0; i < 16; i++)    /* an addend that tips saturation */
						c[i] = (uint8_t)((i % pr_elem_size(o->ec)) ? 0xff : (pr_rand(g) & 1) ? 0x7f : 0xff);
			}
			memcpy(g->st.vr[r.a], a, 16);
			memcpy(g->st.vr[r.b], b, 16);
			memcpy(g->st.vr[r.c], c, 16);
			set_vscr(g, fp);
			pr_case(g);
		}
		pr_end(g);
	}
}

static void gen_sldoi(pr_gen *g, const op *o, int index)
{
	char what[PR_NAME_LEN];
	int v, sh, n;
	regs r;

	for (v = 0; v < 5; v++)
	{
		r = v ? regs_ab[v] : pick_regs(index);
		for (sh = 0; sh < 16; sh++)
		{
			sprintf(what, "SH=%d%s%s", sh, v ? ", " : "", r.what);
			if (!pr_begin(g, o->name, what, VAF(o->xo, r.d, r.a, r.b, sh), 0))
				continue;
			pr_in(g, PR_VR, r.a);
			pr_in(g, PR_VR, r.b);
			vscr_operand(g);
			pr_out(g, PR_VR, r.d);
			for (n = 0; n < 4; n++)
			{
				pr_rand_bytes(g, g->st.vr[r.a], 16);
				pr_rand_bytes(g, g->st.vr[r.b], 16);
				set_vscr(g, 0);
				pr_case(g);
			}
			pr_end(g);
		}
	}
}

/* ---- vD,vB, with or without an immediate ---- */

/* The inputs that show an estimate instruction's lookup table. */
static uint32_t estimate_input(const op *o, uint32_t i)
{
	uint32_t m = (i & 4095) << 11;

	if (o->arg == PR_EST_F32_REL4)      /* 2**x: x = -4 .. 4 in steps of 1/1024 */
	{
		int e = 0, neg = (i < 4096);
		uint32_t v = neg ? 4096 - i : i - 4096;

		if (!v)
			return 0;
		while (!(v & 0x1000))
		{
			v <<= 1;
			e++;
		}
		return (neg ? 0x80000000u : 0) | ((uint32_t)(129 - e) << 23) | ((v & 0xfff) << 11);
	}
	/* one binade each side of 1.0, which covers both cases of the square root */
	return ((i < 4096) ? 0x3f000000u : 0x3f800000u) | m;
}

static void gen_b(pr_gen *g, const op *o, int index, int java)
{
	static const uint32_t none = 0;
	const uint32_t *edges = &none;
	int nedges = 0, lanes = 16 / pr_elem_size(o->eb), i, v, fp = is_fp(o);
	uint32_t n, count, k;
	regs r;
	pr_desc *d;

	edges = pr_edges(o->eb, &nedges);
	for (v = 0; v < 3; v++)
	{
		if (v == 2 && (!o->arg || java))
			continue;
		r = pick_regs(index);
		if (v == 1)
			r.b = r.d;
		if (!pr_begin(g, o->name, vname(v == 1 ? "vD=vB" : v == 2 ? "table sweep" : "",
				fp ? (java ? "Java" : "non-Java") : ""),
				VX(o->xo, r.d, 0, r.b), java ? PR_G_JAVA : 0))
			continue;
		pr_in(g, PR_VR, r.b);
		vscr_operand(g);
		d = pr_out(g, PR_VR, r.d);
		d->est = o->arg;
		count = (v == 2) ? 2048 : v ? ALIAS_CASES : (uint32_t)nedges + g->nrandom;
		for (n = 0; n < count; n++)
		{
			for (i = 0; i < lanes; i++)
			{
				k = n * (uint32_t)lanes + (uint32_t)i;
				if (v == 2)
					pr_put32(g->st.vr[r.b] + i * 4, estimate_input(o, k));
				else if (!v && n < (uint32_t)nedges)    /* every edge in every element */
					pr_put(g->st.vr[r.b], o->eb, i, edges[(n + (uint32_t)i) % (uint32_t)nedges]);
				else
					pr_put(g->st.vr[r.b], o->eb, i, pr_rand_elem(g, o->eb));
			}
			set_vscr(g, fp);
			pr_case(g);
		}
		pr_end(g);
	}
}

static void gen_imm(pr_gen *g, const op *o, int index, int java)
{
	char what[PR_NAME_LEN];
	int i, imm, nimm, nedges, fp = is_fp(o), lanes = 1;
	const uint32_t *edges = pr_edges(o->eb, &nedges);
	uint32_t n, count;
	regs r = pick_regs(index);

	nimm = (o->form == F_SPLT) ? o->arg : 32;
	for (imm = 0; imm < nimm; imm++)
	{
		sprintf(what, "imm=%d%s", imm, !fp ? "" : java ? ", Java" : ", non-Java");
		if (!pr_begin(g, o->name, what, VX(o->xo, r.d, imm, (o->form == F_SPLTI) ? 0 : r.b),
				java ? PR_G_JAVA : 0))
			continue;
		count = 2;
		if (o->form != F_SPLTI)
		{
			pr_in(g, PR_VR, r.b);
			lanes = 16 / pr_elem_size(o->eb);
			count = (o->form == F_SPLT) ? 4 : (uint32_t)(nedges / lanes) + 1 + g->nrandom / 8;
		}
		vscr_operand(g);
		pr_out(g, PR_VR, r.d);
		for (n = 0; n < count; n++)
		{
			if (o->form == F_SPLT)
				pr_rand_bytes(g, g->st.vr[r.b], 16);
			else if (o->form == F_CVT)
				for (i = 0; i < lanes; i++)
				{
					uint32_t k = n * (uint32_t)lanes + (uint32_t)i, x;

					x = (k < (uint32_t)nedges) ? edges[k] : pr_rand_elem(g, o->eb);
					/* bring the interesting limits into range of the scale */
					if (o->eb == PR_ECVT && (n & 1) && ((x >> 23) & 0xff) > (uint32_t)imm + 1 &&
					    ((x >> 23) & 0xff) != 0xff)
						x -= (uint32_t)imm << 23;
					pr_put32(g->st.vr[r.b] + i * 4, x);
				}
			set_vscr(g, fp);
			pr_case(g);
		}
		pr_end(g);
	}
}

/* ---- vsl and vsr ---- */

static void gen_bitshift(pr_gen *g, const op *o, int index)
{
	regs r = pick_regs(index);
	uint32_t n;
	int i, v;
	pr_desc *d;

	for (v = 0; v < 2; v++)
	{
		/* counts that differ between bytes: undefined, but still worth knowing */
		if (!pr_begin(g, o->name, v ? "mixed counts" : "", VX(o->xo, r.d, r.a, r.b), v ? PR_G_UNDEF : 0))
			continue;
		pr_in(g, PR_VR, r.a);
		pr_in(g, PR_VR, r.b);
		if (v)
			pr_in(g, PR_VR, r.d);
		vscr_operand(g);
		d = pr_out(g, PR_VR, r.d);
		if (v)
			memset(d->mask, 0, sizeof(d->mask));
		for (n = 0; n < (v ? 64u : 64u + g->nrandom / 4); n++)
		{
			pr_rand_bytes(g, g->st.vr[r.a], 16);
			pr_rand_bytes(g, g->st.vr[r.b], 16);
			pr_rand_bytes(g, g->st.vr[r.d], 16);
			if (!v)
				for (i = 0; i < 16; i++)
					g->st.vr[r.b][i] = (uint8_t)((g->st.vr[r.b][i] & 0xf8) | (n & 7));
			set_vscr(g, 0);
			pr_case(g);
		}
		pr_end(g);
	}
}

/* ---- VSCR moves ---- */

static void gen_vscr(pr_gen *g, const op *o, int index)
{
	regs r = pick_regs(index);
	int n, to = (o->form == F_MTVSCR);

	if (!pr_begin(g, o->name, "", to ? VX(o->xo, 0, 0, r.b) : VX(o->xo, r.d, 0, 0), 0))
		return;
	vscr_operand(g);
	if (to)
		pr_in(g, PR_VR, r.b);
	else
		pr_out(g, PR_VR, r.d);
	for (n = 0; n < 64; n++)
	{
		g->st.vscr = ((n & 1) ? PR_VSCR_SAT : 0) | ((n & 2) ? PR_VSCR_NJ : 0);
		if (to)
		{
			/* every value of the defined bits, then junk in the reserved ones */
			pr_rand_bytes(g, g->st.vr[r.b], 16);
			if (n < 16)
				pr_put32(g->st.vr[r.b] + 12, ((n & 4) ? PR_VSCR_SAT : 0) | ((n & 8) ? PR_VSCR_NJ : 0));
		}
		pr_case(g);
	}
	pr_end(g);
}

/* ---- memory ---- */

/* Window of test memory that loads and stores use: 64 bytes of 256. */
#define WIN_OFF     64
#define WIN_LEN     64

static const struct { uint8_t a, b; const char *what; } gprs[] =
{
	{ 5, 9, "" },
	{ 0, 7, "rA=0" }    /* means the number 0, not r0 */
};

/* Splits an address in the window over rA and rB, in different ways. */
static void set_address(pr_gen *g, int ra, int rb, uint32_t off)
{
	uint32_t base = g->st.mem_base + WIN_OFF + off, x = 0;

	g->st.gpr[0] = pr_rand(g);
	if (ra)
	{
		x = pr_randn(g, 0x2000) - 0x1000;
		g->st.gpr[ra] = base - x;
		g->st.gpr[rb] = x;
	}
	else
		g->st.gpr[rb] = base;
}

static void address_operands(pr_gen *g, int ra, int rb)
{
	pr_in(g, PR_GPR, ra)->flags = ra ? PR_D_MEMREL : 0;     /* r0 is junk */
	pr_in(g, PR_GPR, rb)->flags = ra ? 0 : PR_D_MEMREL;
}

static void gen_lvs(pr_gen *g, const op *o, int index)
{
	regs r = pick_regs(index);
	int v, n;

	for (v = 0; v < 2; v++)
	{
		if (!pr_begin(g, o->name, gprs[v].what, X31(o->xo, r.d, gprs[v].a, gprs[v].b), 0))
			continue;
		pr_in(g, PR_GPR, gprs[v].a);
		pr_in(g, PR_GPR, gprs[v].b);
		vscr_operand(g);
		pr_out(g, PR_VR, r.d);
		for (n = 0; n < 64; n++)
		{
			/* no memory is accessed, so the address can be anything */
			g->st.gpr[gprs[v].a] = pr_rand(g);
			g->st.gpr[gprs[v].b] = (n < 16) ? (uint32_t)n - (v ? 0 : g->st.gpr[gprs[v].a]) : pr_rand(g);
			set_vscr(g, 0);
			pr_case(g);
		}
		pr_end(g);
	}
}

static void gen_load(pr_gen *g, const op *o, int index)
{
	regs r = pick_regs(index);
	int v, i, n, lane, size = o->arg;
	char what[PR_NAME_LEN];
	pr_desc *d;

	for (v = 0; v < 2; v++)
	{
		/* one group per element, because the undefined bytes move with it */
		for (lane = 0; lane < 16 / size; lane++)
		{
			strcpy(what, gprs[v].what);
			if (size < 16)
				sprintf(what, "element %d%s%s", lane, v ? ", " : "", gprs[v].what);
			if (!pr_begin(g, o->name, what, X31(o->xo, r.d, gprs[v].a, gprs[v].b), 0))
				continue;
			address_operands(g, gprs[v].a, gprs[v].b);
			pr_in_mem(g, WIN_OFF, WIN_LEN);
			vscr_operand(g);
			d = pr_out(g, PR_VR, r.d);
			if (size < 16)
			{
				pr_in(g, PR_VR, r.d);   /* some CPUs might keep the other bytes */
				for (i = 0; i < 16; i++)
					if (i / size != lane)
						d->mask[i] = 0;
			}
			for (n = 0; n < 16; n++)
			{
				pr_rand_bytes(g, g->st.mem + WIN_OFF, WIN_LEN);
				pr_rand_bytes(g, g->st.vr[r.d], 16);
				/* every misalignment, which must be ignored */
				set_address(g, gprs[v].a, gprs[v].b, (uint32_t)(((n & 3) * 16 + lane * size) | (n % size)));
				set_vscr(g, 0);
				pr_case(g);
			}
			pr_end(g);
		}
	}
}

static void gen_store(pr_gen *g, const op *o, int index)
{
	regs r = pick_regs(index);
	int v, n;

	for (v = 0; v < 2; v++)
	{
		if (!pr_begin(g, o->name, gprs[v].what, X31(o->xo, r.d, gprs[v].a, gprs[v].b), 0))
			continue;
		address_operands(g, gprs[v].a, gprs[v].b);
		pr_in(g, PR_VR, r.d);
		pr_in_mem(g, WIN_OFF, WIN_LEN);
		vscr_operand(g);
		pr_out_mem(g, WIN_OFF, WIN_LEN);
		for (n = 0; n < WIN_LEN; n++)
		{
			pr_rand_bytes(g, g->st.mem + WIN_OFF, WIN_LEN);
			pr_rand_bytes(g, g->st.vr[r.d], 16);
			set_address(g, gprs[v].a, gprs[v].b, (uint32_t)n);
			set_vscr(g, 0);
			pr_case(g);
		}
		pr_end(g);
	}
}

/* ---- data streams: hints, so nothing may change and nothing may trap ---- */

static void gen_dst(pr_gen *g, const op *o)
{
	char what[PR_NAME_LEN];
	int strm, v, n;

	for (strm = 0; strm < 4; strm++)
	{
		for (v = 0; v < 2; v++)
		{
			sprintf(what, "stream %d%s", strm, v ? ", bad address" : "");
			if (!pr_begin(g, o->name, what, X31(o->xo, (o->arg << 4) | strm, 5, 9), 0))
				continue;
			pr_in(g, PR_GPR, 5)->flags = v ? 0 : PR_D_MEMREL;
			pr_in(g, PR_GPR, 9);
			vscr_operand(g);
			for (n = 0; n < 8; n++)
			{
				g->st.gpr[5] = v ? (uint32_t)n * 4 : g->st.mem_base + pr_randn(g, PR_MEM_SIZE);
				/* 1-4 blocks of 1-2 vectors, 32 bytes apart */
				g->st.gpr[9] = ((1 + pr_randn(g, 2)) << 24) | ((1 + pr_randn(g, 4)) << 16) | 32;
				set_vscr(g, 0);
				pr_case(g);
			}
			pr_end(g);
		}
	}
}

static void gen_dss(pr_gen *g, const op *o)
{
	char what[PR_NAME_LEN];
	int strm, n;

	for (strm = 0; strm < (o->arg ? 1 : 4); strm++)
	{
		sprintf(what, "stream %d", strm);
		if (!pr_begin(g, o->name, o->arg ? "" : what, X31(o->xo, (o->arg << 4) | strm, 0, 0), 0))
			continue;
		vscr_operand(g);
		for (n = 0; n < 4; n++)
		{
			set_vscr(g, 0);
			pr_case(g);
		}
		pr_end(g);
	}
}

static void generate(pr_gen *g)
{
	const op *o;
	int i, java;

	for (i = 0; i < NUM_OPS; i++)
	{
		o = &ops[i];
		for (java = 0; java <= is_fp(o); java++)
		{
			switch (o->form)
			{
			case F_AB:       gen_ab(g, o, i, 0, java); break;
			case F_B:        gen_b(g, o, i, java); break;
			case F_ABC:      gen_abc(g, o, i, java); break;
			case F_SLDOI:    gen_sldoi(g, o, i); break;
			case F_SPLT:
			case F_SPLTI:
			case F_CVT:      gen_imm(g, o, i, java); break;
			case F_BITSHIFT: gen_bitshift(g, o, i); break;
			case F_MFVSCR:
			case F_MTVSCR:   gen_vscr(g, o, i); break;
			case F_LVS:      gen_lvs(g, o, i); break;
			case F_LOAD:     gen_load(g, o, i); break;
			case F_STORE:    gen_store(g, o, i); break;
			case F_DST:      gen_dst(g, o); break;
			case F_DSS:      gen_dss(g, o); break;
			}
		}
		if (o->form == F_CMP)
			for (java = 0; java <= is_fp(o); java++)
			{
				gen_ab(g, o, i, 0, java);
				gen_ab(g, o, i, 1, java);
			}
	}
}

const pr_module pr_mod_altivec =
{
	"altivec", "all 162 AltiVec instructions", PR_CAP_ALTIVEC, 0, generate
};
