/* Machine state access, random numbers and test values. */
#include <string.h>
#include "internal.h"

void pr_put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

uint32_t pr_get32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

const char *pr_trap_name(int trap)
{
	switch (trap)
	{
	case PR_UNIMPL:       return "unimplemented";
	case PR_TRAP_NONE:    return "none";
	case PR_TRAP_ILLEGAL: return "illegal instruction";
	case PR_TRAP_SEGV:    return "access violation";
	case PR_TRAP_BUS:     return "bus error";
	case PR_TRAP_FPE:     return "floating-point exception";
	case PR_TRAP_TRAP:    return "trap";
	case PR_TRAP_ASSIST:  return "AltiVec assist";
	}
	return "unknown";
}

/* ---- operands <-> bytes ---- */

void pr_load(const pr_state *st, const pr_desc *d, uint8_t *out)
{
	switch (d->cls)
	{
	case PR_VR:    memcpy(out, st->vr[d->num], 16); break;
	case PR_FPR:   memcpy(out, st->fpr[d->num], 8); break;
	case PR_MEM:   memcpy(out, st->mem + d->off, d->len); break;
	case PR_CR:    pr_put32(out, st->cr); break;
	case PR_XER:   pr_put32(out, st->xer); break;
	case PR_VSCR:  pr_put32(out, st->vscr); break;
	case PR_FPSCR: pr_put32(out, st->fpscr); break;
	case PR_GPR:
		pr_put32(out, st->gpr[d->num] - ((d->flags & PR_D_MEMREL) ? st->mem_base : 0));
		break;
	}
}

void pr_store(pr_state *st, const pr_desc *d, const uint8_t *in)
{
	switch (d->cls)
	{
	case PR_VR:    memcpy(st->vr[d->num], in, 16); break;
	case PR_FPR:   memcpy(st->fpr[d->num], in, 8); break;
	case PR_MEM:   memcpy(st->mem + d->off, in, d->len); break;
	case PR_CR:    st->cr = pr_get32(in); break;
	case PR_XER:   st->xer = pr_get32(in); break;
	case PR_VSCR:  st->vscr = pr_get32(in); break;
	case PR_FPSCR: st->fpscr = pr_get32(in); break;
	case PR_GPR:
		st->gpr[d->num] = pr_get32(in) + ((d->flags & PR_D_MEMREL) ? st->mem_base : 0);
		break;
	}
}

void pr_desc_name(const pr_desc *d, char *buf)
{
	switch (d->cls)
	{
	case PR_VR:    sprintf(buf, "v%d", d->num); break;
	case PR_GPR:   sprintf(buf, (d->flags & PR_D_MEMREL) ? "r%d=mem+" : "r%d", d->num); break;
	case PR_FPR:   sprintf(buf, "f%d", d->num); break;
	case PR_CR:    strcpy(buf, "cr"); break;
	case PR_XER:   strcpy(buf, "xer"); break;
	case PR_VSCR:  strcpy(buf, "vscr"); break;
	case PR_FPSCR: strcpy(buf, "fpscr"); break;
	case PR_MEM:   sprintf(buf, "mem+%d", d->off); break;
	default:       strcpy(buf, "?"); break;
	}
}

void pr_print_hex(FILE *fp, const uint8_t *p, size_t len)
{
	size_t i;

	for (i = 0; i < len; i++)
		fprintf(fp, "%s%02x", (i && !(i & 3)) ? " " : "", p[i]);
}

int pr_match(const char *pattern, const char *str)
{
	for (; *pattern; pattern++, str++)
	{
		if (*pattern == '*')
		{
			while (*pattern == '*')
				pattern++;
			if (!*pattern)
				return 1;
			for (; *str; str++)
				if (pr_match(pattern, str))
					return 1;
			return 0;
		}
		if (!*str || (*pattern != '?' && *pattern != *str))
			return 0;
	}
	return !*str;
}

/* ---- random numbers: Marsaglia's xorshift128 ---- */

uint32_t pr_rand(pr_gen *g)
{
	uint32_t *s = g->rng;
	uint32_t t = s[3], u = s[0];

	s[3] = s[2];
	s[2] = s[1];
	s[1] = u;
	t ^= t << 11;
	t ^= t >> 8;
	return s[0] = t ^ u ^ (u >> 19);
}

uint32_t pr_randn(pr_gen *g, uint32_t n)
{
	return (pr_rand(g) >> 8) % n;
}

void pr_seed(pr_gen *g, uint32_t seed, const char *a, const char *b, const char *c)
{
	int i;

	seed = pr_crc32(seed, a, strlen(a) + 1);
	seed = pr_crc32(seed, b, strlen(b) + 1);
	seed = pr_crc32(seed, c, strlen(c) + 1);
	g->rng[0] = seed;
	g->rng[1] = 0x6c078965u;
	g->rng[2] = 0x9908b0dfu;
	g->rng[3] = ~seed;
	for (i = 0; i < 16; i++)
		pr_rand(g);
}

void pr_rand_bytes(pr_gen *g, uint8_t *p, size_t n)
{
	uint32_t r = 0;
	size_t i;

	for (i = 0; i < n; i++)
	{
		if (!(i & 3))
			r = pr_rand(g);
		p[i] = (uint8_t)(r >> 24);
		r <<= 8;
	}
}

/* Junk for every register, so that nothing depends on an undeclared input. */
void pr_junk(pr_gen *g, pr_state *st)
{
	int i;

	pr_rand_bytes(g, &st->vr[0][0], sizeof(st->vr));
	pr_rand_bytes(g, &st->fpr[0][0], sizeof(st->fpr));
	pr_rand_bytes(g, st->mem, sizeof(st->mem));
	for (i = 0; i < 32; i++)
		st->gpr[i] = pr_rand(g);
	st->cr = pr_rand(g);
	st->xer = pr_rand(g) & 0xe000007fu;
	st->vscr = PR_VSCR_NJ;
	st->fpscr = 0;
}

/* ---- test values ---- */

static const uint32_t edges8[] =
{
	0x00, 0x01, 0x02, 0x07, 0x0f, 0x10, 0x3f, 0x40, 0x55, 0x7e, 0x7f,
	0x80, 0x81, 0xaa, 0xc0, 0xfe, 0xff
};

static const uint32_t edges16[] =
{
	0x0000, 0x0001, 0x0002, 0x000f, 0x0010, 0x007f, 0x0080, 0x00ff, 0x0100,
	0x3fff, 0x4000, 0x7ffe, 0x7fff, 0x8000, 0x8001, 0xc000, 0xff00, 0xff7f,
	0xff80, 0xfffe, 0xffff
};

static const uint32_t edges32[] =
{
	0x00000000, 0x00000001, 0x00000002, 0x0000001f, 0x00000020, 0x00007fff,
	0x00008000, 0x0000ffff, 0x00010000, 0x00ffffff, 0x01000001, 0x3fffffff,
	0x40000000, 0x7fffff80, 0x7ffffffe, 0x7fffffff, 0x80000000, 0x80000001,
	0xc0000000, 0xffff0000, 0xffff7fff, 0xffff8000, 0xffffff80, 0xfffffffe,
	0xffffffff
};

static const uint32_t edges_f32[] =
{
	0x00000000, 0x80000000, /* zeros */
	0x3f800000, 0xbf800000, /* one, its neighbours and other small numbers */
	0x3f800001, 0x3f7fffff,
	0x40000000, 0xc0400000,
	0x3f000000, 0xbf000000,
	0x3fc00000, 0x40200000, 0xc0200000,
	0x3effffff, 0x3f000001,
	0x33800000, 0xb4000000, /* 2^-24, 2^-23: rounding against 1.0 */
	0x7f7fffff, 0xff7fffff, /* largest */
	0x7f000000, 0xfe800000,
	0x7f800000, 0xff800000, /* infinities */
	0x7fc00000, 0xffc12345, /* quiet NaNs */
	0x7f800001, 0xffbabcde, /* signalling NaNs */
	0x00800000, 0x80800000, /* smallest normal */
	0x00800001, 0x01000000, 0x80ffffff,
	0x00000001, 0x80000001, /* denormals */
	0x007fffff, 0x807fffff,
	0x00400000,
	0x4b000000, 0xcaffffff, /* around 2^23, where fractions end */
	0x4f000000, 0xcf000000  /* 2^31 */
};

/* Floats around the limits of vctsxs and vctuxs, for any scale factor. */
static const uint32_t edges_cvt[] =
{
	0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f7fffff, 0xbf7fffff,
	0x3fffffff, 0xbfffffff, 0x4effffff, 0x4f000000, 0x4f000001, 0xceffffff,
	0xcf000000, 0xcf000001, 0x4f7fffff, 0x4f800000, 0xcf800000, 0x7f7fffff,
	0xff7fffff, 0x7f800000, 0xff800000, 0x7fc00000, 0xffc00001, 0x7f800001,
	0x00000001, 0x80000001, 0x007fffff, 0x00800000, 0x80800000, 0x3f000000,
	0x4affffff, 0x4b7fffff
};

static const uint32_t edges_pix[] =
{
	0x0000, 0x7fff, 0x8000, 0xffff, 0x7c00, 0x03e0, 0x001f, 0x8210, 0x0421
};

#define EDGES(a) { a, (int)(sizeof(a) / sizeof(a[0])) }
static const struct { const uint32_t *tab; int count; } edge_tab[PR_NUM_E] =
{
	EDGES(edges8), EDGES(edges16), EDGES(edges32), EDGES(edges_f32),
	EDGES(edges_cvt), EDGES(edges_pix)
};

int pr_elem_size(int type)
{
	return (type == PR_E8) ? 1 : (type == PR_E16 || type == PR_EPIX) ? 2 : 4;
}

const uint32_t *pr_edges(int type, int *count)
{
	*count = edge_tab[type].count;
	return edge_tab[type].tab;
}

void pr_put(uint8_t *v, int type, int lane, uint32_t val)
{
	switch (pr_elem_size(type))
	{
	case 1:
		v[lane] = (uint8_t)val;
		break;
	case 2:
		v[lane * 2] = (uint8_t)(val >> 8);
		v[lane * 2 + 1] = (uint8_t)val;
		break;
	default:
		pr_put32(v + lane * 4, val);
		break;
	}
}

uint32_t pr_get(const uint8_t *v, int type, int lane)
{
	switch (pr_elem_size(type))
	{
	case 1:  return v[lane];
	case 2:  return ((uint32_t)v[lane * 2] << 8) | v[lane * 2 + 1];
	default: return pr_get32(v + lane * 4);
	}
}

uint32_t pr_rand_elem(pr_gen *g, int type)
{
	uint32_t r = pr_rand(g);

	if (!pr_randn(g, 5))
		return edge_tab[type].tab[pr_randn(g, (uint32_t)edge_tab[type].count)];

	switch (type)
	{
	case PR_EF32:
		/* mostly moderate exponents, so that operands interact */
		if (pr_randn(g, 4))
			r = (r & 0x807fffffu) | ((120 + pr_randn(g, 16)) << 23);
		break;
	case PR_ECVT:
		if (pr_randn(g, 4))
			r = (r & 0x807fffffu) | ((90 + pr_randn(g, 72)) << 23);
		break;
	default:
		/* sometimes small magnitudes of either sign */
		if (type != PR_EPIX && !pr_randn(g, 4))
		{
			r = pr_randn(g, 16);
			if (pr_rand(g) & 0x100)
				r = ~r;
		}
		break;
	}
	return r;
}

void pr_rand_vec(pr_gen *g, uint8_t *v, int type)
{
	int i, n = 16 / pr_elem_size(type);

	for (i = 0; i < n; i++)
		pr_put(v, type, i, pr_rand_elem(g, type));
}

/* ---- estimates ---- */

/* Finite numbers only; returns 0 for anything else. */
static int to_double(const uint8_t *p, int is64, double *out)
{
	uint32_t hi = pr_get32(p);
	double m;
	int e;

	if (is64)
	{
		e = (int)((hi >> 20) & 0x7ff);
		if (e == 0x7ff)
			return 0;
		m = (double)((hi & 0xfffffu) | (e ? 0x100000u : 0)) + (double)pr_get32(p + 4) / 4294967296.0;
		e = (e ? e : 1) - (1023 + 20);
	}
	else
	{
		e = (int)((hi >> 23) & 0xff);
		if (e == 0xff)
			return 0;
		m = (double)((hi & 0x7fffffu) | (e ? 0x800000u : 0));
		e = (e ? e : 1) - (127 + 23);
	}
	for (; e > 0; e--) m *= 2.0;
	for (; e < 0; e++) m *= 0.5;
	*out = (hi & 0x80000000u) ? -m : m;
	return 1;
}

/*
 * Could a and b both be valid estimates of the same number? Each may be off by
 * the tolerance, so they may differ by twice that. Infinities and NaNs have to
 * match exactly.
 */
int pr_within_estimate(int est, const uint8_t *a, const uint8_t *b)
{
	int is64 = (est == PR_EST_F64_REL8 || est == PR_EST_F64_REL5);
	int size = is64 ? 8 : 4;
	int count = is64 ? 1 : 4;
	double x, y, diff, tol;
	int i;

	for (i = 0; i < count; i++, a += size, b += size)
	{
		if (!memcmp(a, b, (size_t)size))
			continue;
		if (!to_double(a, is64, &x) || !to_double(b, is64, &y))
			return 0;
		diff = (x > y) ? x - y : y - x;
		if (x < 0)
			x = -x;
		switch (est)
		{
		case PR_EST_F32_REL12: tol = x * 2.0 / 4095.0; break;
		case PR_EST_F32_REL4:  tol = x * 2.0 / 15.0; break;
		case PR_EST_F32_ABS5:  tol = 2.0 / 32.0; break;
		case PR_EST_F64_REL8:  tol = x * 2.0 / 255.0; break;
		case PR_EST_F64_REL5:  tol = x * 2.0 / 31.0; break;
		default:               return 0;
		}
		if (diff > tol)
			return 0;
	}
	return 1;
}
