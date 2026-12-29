/*
 * The estimate instructions of the PowerPC 7400 (G4), bit for bit.
 *
 * Worked out from ppcref recordings of two Power Mac G4s, which agree with each
 * other, and proven with the "dense" module on one of them. The tables of vrefp and vrsqrtefp are the ones that the 750 family
 * uses for fres and frsqrte.
 */
#include "est7400.h"

#define F32_INF     0x7f800000u
#define F32_QNAN    0x7fc00000u
#define F32_SIGN    0x80000000u
#define F32_ONE     0x3f800000u

/*
 * Splits a finite, nonzero float into a 24-bit significand (bit 23 set) and a
 * biased exponent, which is 0 or less for denormals.
 */
static uint32_t split32(uint32_t x, int *exp)
{
	uint32_t m = x & 0x7fffffu;
	int e = (int)((x >> 23) & 0xff);

	if (e)
		m |= 0x800000u;
	else
		for (e = 1; !(m & 0x800000u); e--)
			m <<= 1;
	*exp = e;
	return m;
}

/* Builds a float. Denormal results are truncated, or 0 in non-Java mode. */
static uint32_t join32(uint32_t sign, uint32_t m, int e, int nj)
{
	if (e >= 255)
		return sign | F32_INF;
	if (e > 0)
		return sign | ((uint32_t)e << 23) | (m & 0x7fffffu);
	if (nj || e < -22)
		return sign;
	return sign | (m >> (1 - e));
}

static int is_nan32(uint32_t x)
{
	return (x & ~F32_SIGN) > F32_INF;
}

static int is_zero32(uint32_t x, int nj)
{
	return nj ? !(x & F32_INF) : !(x & ~F32_SIGN);
}

typedef struct { uint32_t base, slope; } segment;

/*
 * 1/x for x in [1, 2), in 32 segments. The base is the 24-bit significand of the
 * result, and the slope is per 1/16384 of x.
 */
static const segment recip[32] =
{
	{ 0xfff800, 0x3e1 }, { 0xf83800, 0x3a7 }, { 0xf0ea00, 0x371 }, { 0xea0800, 0x340 },
	{ 0xe38800, 0x313 }, { 0xdd6200, 0x2ea }, { 0xd79000, 0x2c4 }, { 0xd20800, 0x2a0 },
	{ 0xccc800, 0x27f }, { 0xc7ca00, 0x261 }, { 0xc30800, 0x245 }, { 0xbe8000, 0x22a },
	{ 0xba2c00, 0x212 }, { 0xb60800, 0x1fb }, { 0xb21400, 0x1e5 }, { 0xae4a00, 0x1d1 },
	{ 0xaaa800, 0x1be }, { 0xa72c00, 0x1ac }, { 0xa3d600, 0x19b }, { 0xa09e00, 0x18b },
	{ 0x9d8800, 0x17c }, { 0x9a9000, 0x16e }, { 0x97ae00, 0x15b }, { 0x94f800, 0x15b },
	{ 0x924400, 0x143 }, { 0x8fbe00, 0x143 }, { 0x8d3800, 0x12d }, { 0x8ade00, 0x12d },
	{ 0x888400, 0x11a }, { 0x865000, 0x11a }, { 0x841c00, 0x108 }, { 0x820c00, 0x106 }
};

uint32_t est7400_vrefp(uint32_t x, int nj)
{
	uint32_t sign = x & F32_SIGN, m;
	const segment *s;
	int e;

	if (is_nan32(x))
		return x | 0x400000u;
	if ((x & ~F32_SIGN) == F32_INF)
		return sign;
	if (is_zero32(x, nj))
		return sign | F32_INF;
	if ((x & ~F32_SIGN) == 0x7e800000u)     /* 2^126: not the denormal it should be */
		return sign | 0x800000u;
	m = split32(x, &e) & 0x7fffffu;
	s = &recip[m >> 18];
	return join32(sign, s->base - s->slope * ((m & 0x3ffff) >> 9), 253 - e, nj);
}

/*
 * 1/sqrt(x), first for x in [2, 4) and then for [1, 2), in 16 segments each.
 * These have two more fraction bits, which are rounded off to nearest even.
 */
static const segment rsqrt[32] =
{
	{ 0x2d3f400, 0x568 }, { 0x2be5c00, 0x4f3 }, { 0x2aa9400, 0x48d }, { 0x2986000, 0x435 },
	{ 0x2879000, 0x3e7 }, { 0x277f800, 0x3a2 }, { 0x2697000, 0x365 }, { 0x25be000, 0x32e },
	{ 0x24f2800, 0x2fc }, { 0x2433800, 0x2d0 }, { 0x237f800, 0x2a8 }, { 0x22d5c00, 0x283 },
	{ 0x2235000, 0x261 }, { 0x219cc00, 0x243 }, { 0x210c400, 0x226 }, { 0x2082c00, 0x20b },
	{ 0x3ffd000, 0x7a4 }, { 0x3e14800, 0x700 }, { 0x3c55000, 0x670 }, { 0x3ab9000, 0x5f2 },
	{ 0x393c800, 0x584 }, { 0x37db800, 0x524 }, { 0x3693000, 0x4cc }, { 0x3560000, 0x47e },
	{ 0x3440800, 0x43a }, { 0x3332800, 0x3fa }, { 0x3234000, 0x3c2 }, { 0x3143800, 0x38e },
	{ 0x3060800, 0x35e }, { 0x2f89000, 0x332 }, { 0x2ebc800, 0x30a }, { 0x2dfa000, 0x2e6 }
};

static uint32_t rsqrt_table(uint32_t m, int *e)
{
	int odd = *e & 1;
	const segment *s = &rsqrt[(odd << 4) | ((m >> 19) & 15)];
	uint32_t v = s->base - s->slope * ((m & 0x7ffff) >> 9);

	*e = (380 - *e - odd) / 2;
	return (v + 1 + ((v >> 2) & 1)) >> 2;
}

uint32_t est7400_vrsqrtefp(uint32_t x, int nj)
{
	uint32_t m;
	int e;

	if (is_nan32(x))
		return x | 0x400000u;
	if (is_zero32(x, nj))
		return (x & F32_SIGN) | F32_INF;
	if (x & F32_SIGN)
		return F32_QNAN;
	if (x == F32_INF)
		return 0;
	m = split32(x, &e);
	if (e > 0)
		m = rsqrt_table(m, &e);
	else
	{
		/*
		 * Denormals: 1.m and 2^e are estimated separately, and then multiplied.
		 * This is Mac OS X's doing, see est7400.h.
		 */
		uint64_t p;
		int shift, em = 127;

		p = (uint64_t)rsqrt_table(m, &em) * rsqrt_table(0x800000u, &e);
		shift = (p >> 47) ? 24 : 23;
		e += em - 127 + shift - 23;
		m = (uint32_t)(p >> shift);
		p &= ((uint64_t)1 << shift) - 1;
		p = (p << 1) + (m & 1);             /* round to nearest even */
		m += (p > ((uint64_t)1 << shift));
	}
	return join32(0, m, e, nj);
}

/* log2(x) for x in [1, 2), at every 1/32, in units of 1/64. */
static const uint8_t log2_base[32] =
{
	 0,  3,  6,  8, 11, 13, 16, 18, 20, 22, 24, 26, 28, 30, 32, 34,
	36, 38, 40, 42, 44, 46, 48, 50, 52, 53, 54, 56, 58, 60, 61, 62
};

uint32_t est7400_vlogefp(uint32_t x, int nj)
{
	uint32_t m, i, t, sign = 0;
	int e, v;

	if (is_nan32(x))
		return x | 0x400000u;
	if (is_zero32(x, nj))
		return F32_SIGN | F32_INF;
	if (x & F32_SIGN)
		return F32_QNAN;
	if (x == F32_INF)
		return x;

	/* fixed point with 12 fraction bits; the slope is 1, or 1/2 in some segments */
	m = split32(x, &e) & 0x7fffffu;
	i = m >> 18;
	t = (m >> 11) & 127;
	if (i == 24 || i == 25 || i == 29 || i == 30)
		t >>= 1;
	v = (e - 127) * 4096 + (int)(log2_base[i] * 64 + t);

	/* this always fits a float exactly */
	if (!v)
		return 0;
	if (v < 0)
	{
		sign = F32_SIGN;
		v = -v;
	}
	m = (uint32_t)v;
	for (e = 127 + 11; !(m & 0x800000u); e--)
		m <<= 1;
	return join32(sign, m, e, nj);
}

/* 2^x - 1 for x in [0, 1), at every 1/32, in units of 1/64. */
static const uint8_t exp2_base[32] =
{
	 0,  1,  2,  3,  4,  6,  8, 10, 12, 14, 16, 18, 20, 22, 24, 26,
	28, 30, 32, 34, 36, 38, 40, 42, 44, 46, 49, 51, 54, 56, 59, 61
};

uint32_t est7400_vexptefp(uint32_t x, int nj)
{
	uint32_t m, v, f, i, t;
	int e;

	if (is_nan32(x))
		return x | 0x400000u;
	if (is_zero32(x, 1))
		return F32_ONE;
	m = split32(x, &e);
	if (e >= 127 + 8)                       /* 256 and up, infinity */
		return (x & F32_SIGN) ? 0 : F32_INF;

	/*
	 * Truncate to 15 fraction bits, negate if necessary, and then round down to
	 * 12. The offset of 512 keeps it positive.
	 */
	v = (e < 127 - 15) ? 0 : m >> (127 + 8 - e);
	v = (512u << 15) + ((x & F32_SIGN) ? 0u - v : v);
	v >>= 3;
	e = (int)(v >> 12) - 512 + 127;

	/* the slope is 1, or 1/2 up to 1/8; the last segment has a step in it */
	f = v & 4095;
	i = f >> 7;
	t = f & 127;
	if (i < 4)
		t >>= 1;
	else if (f >= 4032)
		t += 64;
	return join32(0, 0x800000u | ((exp2_base[i] * 64 + t) << 11), e, nj);
}

/* ---- scalar ---- */

#define F64_BITS(hi)    ((uint64_t)(hi) << 32)
#define F64_SIGN        F64_BITS(0x80000000u)
#define F64_INF         F64_BITS(0x7ff00000u)
#define F64_QNAN        F64_BITS(0x7ff80000u)
#define F64_QUIET       F64_BITS(0x00080000u)
#define F64_HIDDEN      F64_BITS(0x00100000u)
#define F64_MAX_SINGLE  (F64_BITS(0x47efffffu) | 0xe0000000u)

#define FPSCR_FX        0x80000000u
#define FPSCR_FEX       0x40000000u
#define FPSCR_VX        0x20000000u
#define FPSCR_OX        0x10000000u
#define FPSCR_UX        0x08000000u
#define FPSCR_ZX        0x04000000u
#define FPSCR_XX        0x02000000u
#define FPSCR_VXSNAN    0x01000000u
#define FPSCR_VXALL     0x01f80700u
#define FPSCR_FR        0x00040000u
#define FPSCR_FI        0x00020000u
#define FPSCR_FPRF      0x0001f000u
#define FPSCR_VXSQRT    0x00000200u
#define FPSCR_VE        0x00000080u
#define FPSCR_OE        0x00000040u
#define FPSCR_UE        0x00000020u
#define FPSCR_ZE        0x00000010u
#define FPSCR_NI        0x00000004u

/* FPRF for a result, where numbers below 2^min_exp count as denormal. */
static uint32_t fprf(uint64_t r, int min_exp)
{
	int neg = (int)(r >> 63), e = (int)((r >> 52) & 0x7ff);
	uint64_t mag = r & ~F64_SIGN;

	if (mag > F64_INF)  return 0x11000;
	if (mag == F64_INF) return neg ? 0x09000 : 0x05000;
	if (!mag)           return neg ? 0x12000 : 0x02000;
	return (neg ? 0x08000u : 0x04000u) | ((e < min_exp + 1023) ? 0x10000u : 0);
}

/* Sets FR, FI and exception bits, and works out FX, VX and FEX. */
static uint32_t raise(uint32_t fpscr, uint32_t flags)
{
	uint32_t old = fpscr;

	fpscr = (fpscr & ~(FPSCR_FR | FPSCR_FI | FPSCR_VX | FPSCR_FEX)) | flags;
	if (fpscr & ~old & (FPSCR_OX | FPSCR_UX | FPSCR_ZX | FPSCR_XX | FPSCR_VXALL))
		fpscr |= FPSCR_FX;
	if (fpscr & FPSCR_VXALL)
		fpscr |= FPSCR_VX;
	/* VX, OX, UX, ZX and XX are in the same order as their enable bits */
	if ((fpscr >> 22) & fpscr & 0xf8)
		fpscr |= FPSCR_FEX;
	return fpscr;
}

static uint64_t split64(uint64_t x, int *exp)
{
	uint64_t m = x & (F64_HIDDEN - 1);
	int e = (int)((x >> 52) & 0x7ff);

	if (e)
		m |= F64_HIDDEN;
	else
		for (e = 1; !(m & F64_HIDDEN); e--)
			m <<= 1;
	*exp = e;
	return m;
}

/*
 * Rounds sig * 2^(e - 11) to single precision in the usual way, where sig has
 * 12 bits, the top one set. Only denormals can be inexact.
 */
static uint64_t round_single(uint64_t sign, uint32_t sig, int e, uint32_t fpscr, uint32_t *flags)
{
	uint32_t rest, half;
	int shift, up, rn = (int)(fpscr & 3);

	if (e > 127)
	{
		if (fpscr & FPSCR_OE)
		{
			*flags = FPSCR_OX;
			e -= 192;
		}
		else
		{
			*flags = FPSCR_OX | FPSCR_XX | FPSCR_FI;
			if (rn == 1 || rn == (sign ? 2 : 3))
				return sign | F64_MAX_SINGLE;
			return sign | F64_INF;
		}
	}
	else if (e < -126)
	{
		if (fpscr & FPSCR_UE)
		{
			*flags = FPSCR_UX;
			e += 192;
		}
		else if (fpscr & FPSCR_NI)
		{
			*flags = FPSCR_UX | FPSCR_XX | FPSCR_FI;
			return sign;
		}
		else if (e < -149 + 11)
		{
			/* the last bit that counts is 2^-149 */
			shift = -149 + 11 - e;
			if (shift > 13)
				shift = 13;             /* all of it is below half a unit */
			rest = sig & ((1u << shift) - 1);
			half = 1u << (shift - 1);
			sig >>= shift;
			switch (rn)
			{
			case 0:  up = rest > half || (rest == half && (sig & 1)); break;
			case 1:  up = 0; break;
			case 2:  up = rest && !sign; break;
			default: up = rest && sign; break;
			}
			if (rest)
				*flags = FPSCR_UX | FPSCR_XX | FPSCR_FI | (up ? FPSCR_FR : 0);
			sig += (uint32_t)up;
			if (!sig)
				return sign;
			for (e = -149 + 11; !(sig & 0x800); e--)
				sig <<= 1;
		}
	}
	return sign | ((uint64_t)(e + 1023) << 52) | ((uint64_t)(sig & 0x7ff) << 41);
}

/* The exact reciprocal, truncated to 12 significant bits and then rounded to single. */
void est7400_fres(uint64_t *frd, uint64_t frb, uint32_t *fpscr)
{
	uint64_t sign = frb & F64_SIGN, mag = frb & ~F64_SIGN, m, r;
	uint32_t flags = 0;
	int e;

	if (mag > F64_INF)
	{
		if (!(frb & F64_QUIET))
			flags = FPSCR_VXSNAN;
		r = (frb | F64_QUIET) & ~(uint64_t)0x1fffffffu;
	}
	else if (mag == F64_INF)
		r = sign;
	else if (!mag)
	{
		flags = FPSCR_ZX;
		r = sign | F64_INF;
	}
	else
	{
		m = split64(frb, &e);
		e = 1023 - e;
		if (m == F64_HIDDEN)
			r = round_single(sign, 0x800, e, *fpscr, &flags);
		else        /* 2^64 / m has 12 bits here, and m never divides 2^64 */
			r = round_single(sign, (uint32_t)(~(uint64_t)0 / m), e - 1, *fpscr, &flags);
	}
	*fpscr = raise(*fpscr, flags);
	if (((flags & FPSCR_VXSNAN) && (*fpscr & FPSCR_VE)) || ((flags & FPSCR_ZX) && (*fpscr & FPSCR_ZE)))
		return;
	/* with UE set, the exponent of a tiny result was moved up instead */
	*fpscr = (*fpscr & ~FPSCR_FPRF) | fprf(r, (flags == FPSCR_UX) ? -1022 : -126);
	*frd = r;
}

/* The upper 7 fraction bits of 1/sqrt(x) for x in [2, 4) and then [1, 2). */
static const uint8_t frsqrte_tab[32] =
{
	0x32, 0x2d, 0x28, 0x24, 0x20, 0x1c, 0x19, 0x15, 0x12, 0x0f, 0x0d, 0x0a, 0x08, 0x05, 0x03, 0x01,
	0x7c, 0x75, 0x6e, 0x68, 0x62, 0x5d, 0x58, 0x53, 0x4f, 0x4b, 0x47, 0x43, 0x40, 0x3d, 0x39, 0x36
};

void est7400_frsqrte(uint64_t *frd, uint64_t frb, uint32_t *fpscr)
{
	uint64_t mag = frb & ~F64_SIGN, m, r;
	uint32_t flags = 0;
	int e, odd;

	if (mag > F64_INF)
	{
		if (!(frb & F64_QUIET))
			flags = FPSCR_VXSNAN;
		r = frb | F64_QUIET;
	}
	else if (!mag)
	{
		flags = FPSCR_ZX;
		r = frb | F64_INF;
	}
	else if (frb & F64_SIGN)
	{
		flags = FPSCR_VXSQRT;
		r = F64_QNAN;
	}
	else if (frb == F64_INF)
		r = 0;
	else
	{
		m = split64(frb, &e);
		odd = e & 1;
		r = ((uint64_t)((3068 - e - odd) / 2) << 52) |
			((uint64_t)frsqrte_tab[(odd << 4) | ((m >> 48) & 15)] << 45);
	}
	*fpscr = raise(*fpscr, flags);
	if (((flags & (FPSCR_VXSNAN | FPSCR_VXSQRT)) && (*fpscr & FPSCR_VE)) || ((flags & FPSCR_ZX) && (*fpscr & FPSCR_ZE)))
		return;
	*fpscr = (*fpscr & ~FPSCR_FPRF) | fprf(r, -1022);
	*frd = r;
}
