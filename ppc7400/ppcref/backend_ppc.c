/*
 * Native backend: runs the instruction on this PowerPC, from user mode.
 *
 * It builds a small routine in memory that loads every test register from a
 * block, runs the instruction words under test, and stores every register
 * again. Being generated from raw opcodes, it needs no AltiVec support from the
 * compiler or assembler, and it can run encodings that they would refuse.
 *
 * 32-bit big-endian only: Mac OS X, and Linux for testing.
 */
#include "ppcref.h"

#if (defined(__ppc__) || defined(__PPC__) || defined(__powerpc__)) && \
	!defined(__ppc64__) && !defined(__powerpc64__) && !defined(__LITTLE_ENDIAN__)

#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <string.h>
#include <sys/types.h>
#include <sys/mman.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#include <sys/utsname.h>
#else
#include <sys/auxv.h>
#include <sys/utsname.h>
#endif

#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif

/* Everything the generated code touches, addressed from r3. */
typedef struct block
{
	uint8_t  vr[32][16];        /* must stay 16-byte aligned */
	uint8_t  vscr[16];
	uint8_t  save_vr[12][16];   /* v20-v31 */
	uint8_t  save_vscr[16];
	uint8_t  fpr[14][8];
	uint8_t  fpscr[8];
	uint8_t  save_fpscr[8];
	uint32_t gpr[32];
	uint32_t cr, xer;
	uint32_t save_cr, save_xer, save_vrsave;
} block;

/* Memory layout of the one mapping that holds it all. */
#define MAP_SIZE    0x4000
#define OFF_CODE    0x0000
#define OFF_BLOCK   0x2000
#define OFF_MEM     0x3000
#define MAX_CODE    0x1800

/*
 * r1, r2 and r13-r31 belong to the ABI, r3 addresses the block, and r11 and r12
 * are scratch. That leaves these for tests. f14-f31 belong to the ABI too.
 */
#define TEST_GPRS   0x000007f1u     /* r0, r4-r10 */
#define TEST_FPRS   0x00003fffu     /* f0-f13 */

static uint8_t  *mapping;
static block    *blk;
static uint32_t *code_test;         /* the slots for the words under test */
static uint32_t *code_restore;      /* entry that only undoes the setup */
static uint32_t *emit_ptr;
static int       have_altivec;
static uint32_t  loaded[PR_MAX_INSN];

/* ---- code generation ---- */

static void emit(uint32_t w)
{
	*emit_ptr++ = w;
}

#define NOP                 0x60000000u
#define BLR                 0x4e800020u
#define D_FORM(op,t,a,d)    (((uint32_t)(op) << 26) | ((uint32_t)(t) << 21) | ((uint32_t)(a) << 16) | ((uint32_t)(d) & 0xffffu))
#define X_FORM(op,t,a,b,xo) (((uint32_t)(op) << 26) | ((uint32_t)(t) << 21) | ((uint32_t)(a) << 16) | ((uint32_t)(b) << 11) | ((uint32_t)(xo) << 1))
#define SPR_FIELD(n)        ((n) & 31), ((n) >> 5)

static void li(int r, int v)                { emit(D_FORM(14, r, 0, v)); }
static void lwz(int r, size_t off)          { emit(D_FORM(32, r, 3, off)); }
static void stw(int r, size_t off)          { emit(D_FORM(36, r, 3, off)); }
static void lfd(int f, size_t off)          { emit(D_FORM(50, f, 3, off)); }
static void stfd(int f, size_t off)         { emit(D_FORM(54, f, 3, off)); }
static void lvx(int v, size_t off)          { li(11, (int)off); emit(X_FORM(31, v, 3, 11, 103)); }
static void stvx(int v, size_t off)         { li(11, (int)off); emit(X_FORM(31, v, 3, 11, 231)); }
static void mtvscr(int v)                   { emit((4u << 26) | ((uint32_t)v << 11) | 1604u); }
static void mfvscr(int v)                   { emit((4u << 26) | ((uint32_t)v << 21) | 1540u); }
static void mtspr2(int r, int lo, int hi)   { emit(X_FORM(31, r, lo, hi, 467)); }
static void mfspr2(int r, int lo, int hi)   { emit(X_FORM(31, r, lo, hi, 339)); }
static void mtcr(int r)                     { emit(X_FORM(31, r, 0, 0, 144) | (0xffu << 12)); }
static void mfcr(int r)                     { emit(X_FORM(31, r, 0, 0, 19)); }
static void mtfsf(int f)                    { emit((63u << 26) | (0xffu << 17) | ((uint32_t)f << 11) | (711u << 1)); }
static void mffs(int f)                     { emit(X_FORM(63, f, 0, 0, 583)); }

#define SPR_XER     1
#define SPR_VRSAVE  256
#define OFF(field)  offsetof(block, field)

static void flush_code(const void *start, size_t len)
{
	const char *p = (const char *)((size_t)start & ~(size_t)31);
	const char *end = (const char *)start + len;
	const char *q;

	/* one instruction per statement: Apple's assembler treats ; as a comment */
	for (q = p; q < end; q += 32)
		__asm__ volatile ("dcbst 0,%0" : : "r" (q) : "memory");
	__asm__ volatile ("sync" : : : "memory");
	for (q = p; q < end; q += 32)
		__asm__ volatile ("icbi 0,%0" : : "r" (q) : "memory");
	__asm__ volatile ("sync" : : : "memory");
	__asm__ volatile ("isync" : : : "memory");
}

static void build_code(void)
{
	uint32_t *start = (uint32_t *)(void *)(mapping + OFF_CODE);
	int i;

	emit_ptr = start;

	/* save what the ABI wants back */
	mfcr(12);
	stw(12, OFF(save_cr));
	mfspr2(12, SPR_FIELD(SPR_XER));
	stw(12, OFF(save_xer));
	mffs(0);
	stfd(0, OFF(save_fpscr));
	if (have_altivec)
	{
		/* Mac OS X only preserves the registers marked in VRSAVE */
		mfspr2(12, SPR_FIELD(SPR_VRSAVE));
		stw(12, OFF(save_vrsave));
		li(12, -1);
		mtspr2(12, SPR_FIELD(SPR_VRSAVE));
		for (i = 0; i < 12; i++)
			stvx(20 + i, OFF(save_vr) + (size_t)i * 16);
		mfvscr(0);
		stvx(0, OFF(save_vscr));

		/* load the test state */
		lvx(0, OFF(vscr));
		mtvscr(0);
		for (i = 0; i < 32; i++)
			lvx(i, OFF(vr) + (size_t)i * 16);
	}
	lfd(0, OFF(fpscr));
	mtfsf(0);
	for (i = 0; i < 14; i++)
		lfd(i, OFF(fpr) + (size_t)i * 8);
	lwz(12, OFF(xer));
	mtspr2(12, SPR_FIELD(SPR_XER));
	lwz(12, OFF(cr));
	mtcr(12);
	for (i = 0; i < 32; i++)
		if ((TEST_GPRS >> i) & 1)
			lwz(i, OFF(gpr) + (size_t)i * 4);

	code_test = emit_ptr;
	for (i = 0; i < PR_MAX_INSN; i++)
		emit(NOP);

	/* store it again */
	for (i = 0; i < 32; i++)
		if ((TEST_GPRS >> i) & 1)
			stw(i, OFF(gpr) + (size_t)i * 4);
	mfcr(12);
	stw(12, OFF(cr));
	mfspr2(12, SPR_FIELD(SPR_XER));
	stw(12, OFF(xer));
	for (i = 0; i < 14; i++)
		stfd(i, OFF(fpr) + (size_t)i * 8);
	mffs(0);
	stfd(0, OFF(fpscr));
	if (have_altivec)
	{
		for (i = 0; i < 32; i++)
			stvx(i, OFF(vr) + (size_t)i * 16);
		mfvscr(0);
		stvx(0, OFF(vscr));
	}

	code_restore = emit_ptr;
	if (have_altivec)
	{
		lvx(0, OFF(save_vscr));
		mtvscr(0);
		for (i = 0; i < 12; i++)
			lvx(20 + i, OFF(save_vr) + (size_t)i * 16);
		lwz(12, OFF(save_vrsave));
		mtspr2(12, SPR_FIELD(SPR_VRSAVE));
	}
	lfd(0, OFF(save_fpscr));
	mtfsf(0);
	lwz(12, OFF(save_xer));
	mtspr2(12, SPR_FIELD(SPR_XER));
	lwz(12, OFF(save_cr));
	mtcr(12);
	emit(BLR);

	flush_code(start, (size_t)((char *)emit_ptr - (char *)start));
}

typedef void (*code_fn)(block *);

static void call_code(uint32_t *entry)
{
	union { uint32_t *p; code_fn fn; } u;

	u.p = entry;
	u.fn(blk);
}

/* ---- traps ---- */

static sigjmp_buf trap_env;
static volatile sig_atomic_t trap_armed;

static void on_signal(int sig)
{
	if (trap_armed)
		siglongjmp(trap_env, sig);
	signal(sig, SIG_DFL);           /* a bug in ppcref itself */
}

static int trap_code(int sig)
{
	switch (sig)
	{
	case SIGILL:  return PR_TRAP_ILLEGAL;
	case SIGSEGV: return PR_TRAP_SEGV;
	case SIGBUS:  return PR_TRAP_BUS;
	case SIGFPE:  return PR_TRAP_FPE;
	}
	return PR_TRAP_TRAP;
}

static void catch_signals(void)
{
	static const int sigs[] = { SIGILL, SIGSEGV, SIGBUS, SIGFPE, SIGTRAP };
	struct sigaction sa;
	size_t i;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_signal;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = SA_NODEFER;       /* left through siglongjmp without a mask */
	for (i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++)
		sigaction(sigs[i], &sa, NULL);
}

/* ---- the backend ---- */

#define IS_MTVSCR(w)    (((w) & 0xfc0007ffu) == 0x10000644u)

static int ppc_run(pr_backend *be, pr_state *st, const uint32_t *insn, int ninsn)
{
	uint8_t *mem = mapping + OFF_MEM;
	uint32_t vscr_in = st->vscr;
	uint32_t words[PR_MAX_INSN];
	volatile int sets_vscr = 0;     /* survives siglongjmp */
	int i, sig;

	(void)be;
	memcpy(blk->vr, st->vr, sizeof(blk->vr));
	memset(blk->vscr, 0, sizeof(blk->vscr));
	pr_put32(blk->vscr + 12, st->vscr);
	memcpy(blk->fpr, st->fpr, sizeof(blk->fpr));
	memset(blk->fpscr, 0, sizeof(blk->fpscr));
	pr_put32(blk->fpscr + 4, st->fpscr);
	memcpy(blk->gpr, st->gpr, sizeof(blk->gpr));
	blk->cr = st->cr;
	blk->xer = st->xer;
	memcpy(mem, st->mem, PR_MEM_SIZE);

	/*
	 * Only touch the code when it changes: besides the flush, writing to it
	 * would make an emulator with a recompiler translate it all again.
	 */
	for (i = 0; i < PR_MAX_INSN; i++)
	{
		words[i] = (i < ninsn) ? insn[i] : NOP;
		sets_vscr |= IS_MTVSCR(words[i]);
	}
	if (memcmp(loaded, words, sizeof(loaded)))
	{
		memcpy(loaded, words, sizeof(loaded));
		memcpy(code_test, words, sizeof(loaded));
		flush_code(code_test, sizeof(loaded));
	}

	sig = sigsetjmp(trap_env, 0);
	if (!sig)
	{
		trap_armed = 1;
		call_code((uint32_t *)(void *)(mapping + OFF_CODE));
		trap_armed = 0;
	}
	else
	{
		trap_armed = 0;
		call_code(code_restore);
		return trap_code(sig);
	}

	memcpy(st->vr, blk->vr, sizeof(blk->vr));
	st->vscr = pr_get32(blk->vscr + 12);
	memcpy(st->fpr, blk->fpr, sizeof(blk->fpr));
	st->fpscr = pr_get32(blk->fpscr + 4);
	memcpy(st->gpr, blk->gpr, sizeof(blk->gpr));
	st->cr = blk->cr;
	st->xer = blk->xer;
	memcpy(st->mem, mem, PR_MEM_SIZE);
	if (!have_altivec)
		st->vscr = vscr_in;

	/*
	 * A kernel may handle the AltiVec assist exception by setting NJ and running
	 * the instruction again, as in xnu-792's osfmk/ppc/AltiAssist.s. From user
	 * mode, that looks like NJ turning itself on. (Mac OS X 10.4.11 on a 7400
	 * has not been seen to do it.)
	 */
	if (have_altivec && !sets_vscr && !(vscr_in & PR_VSCR_NJ) && (st->vscr & PR_VSCR_NJ))
		return PR_TRAP_ASSIST;
	return PR_TRAP_NONE;
}

#ifdef __APPLE__
/* Some of these are 32-bit and some 64-bit, depending on the OS version. */
static int sysctl_int(const char *name, uint32_t *out)
{
	uint32_t v[2];
	size_t len = sizeof(v);

	if (sysctlbyname(name, v, &len, NULL, 0))
		return -1;
	*out = (len == sizeof(v)) ? v[1] : v[0];
	return 0;
}
#endif

static int detect_altivec(void)
{
#ifdef __APPLE__
	uint32_t v = 0;

	if (!sysctl_int("hw.optional.altivec", &v) || !sysctl_int("hw.vectorunit", &v))
		return v != 0;
	return 0;
#else
	return (getauxval(AT_HWCAP) & 0x10000000ul) != 0;
#endif
}

static int ppc_init(pr_backend *be)
{
	void *p = mmap(NULL, MAP_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

	if (p == MAP_FAILED)
	{
		perror("ppcref: mmap");
		return -1;
	}
	mapping = (uint8_t *)p;
	blk = (block *)(void *)(mapping + OFF_BLOCK);
	have_altivec = detect_altivec();
	build_code();
	if ((size_t)((char *)emit_ptr - (char *)mapping) > MAX_CODE)
	{
		fprintf(stderr, "ppcref: generated code is too long\n");
		return -1;
	}
	catch_signals();

	be->caps = PR_CAP_BASE | PR_CAP_FPU | PR_CAP_OS_ASSIST | (have_altivec ? PR_CAP_ALTIVEC : 0);
	be->mem_base = (uint32_t)(size_t)(mapping + OFF_MEM);
	be->num_vr = have_altivec ? 32 : 0;
	be->gpr_mask = TEST_GPRS;
	be->fpr_mask = TEST_FPRS;
	return 0;
}

static uint32_t timebase(void)
{
	uint32_t t;

	__asm__ volatile ("mftb %0" : "=r" (t));
	return t;
}

/* The shortest time for vA = vB = a, in time base ticks. */
static uint32_t time_op(uint32_t insn, uint32_t a, uint32_t vscr)
{
	pr_state st;
	uint32_t t, best = 0xffffffffu;
	int i;

	memset(&st, 0, sizeof(st));
	for (i = 0; i < 16; i += 4)
	{
		pr_put32(st.vr[1] + i, a);
		pr_put32(st.vr[2] + i, a);
	}
	st.vscr = vscr;
	if (ppc_run(NULL, &st, &insn, 1))
		return 0;
	for (i = 0; i < 200; i++)
	{
		memset(blk->vscr, 0, sizeof(blk->vscr));
		pr_put32(blk->vscr + 12, vscr);
		t = timebase();
		call_code((uint32_t *)(void *)(mapping + OFF_CODE));
		t = timebase() - t;
		if (t < best)
			best = t;
	}
	return best;
}

/*
 * Whether denormals take longer in Java mode. If so, the instruction raises an
 * AltiVec assist and the OS finishes it, so the results are the OS's.
 */
static void describe_denormals(char *buf)
{
	static const struct { const char *name; int xo; uint32_t x; } ops[] =
	{
		{ "vaddfp",    10,  0x00400000 },
		{ "vcmpgtfp",  710, 0x00400000 },
		{ "vrfin",     522, 0x00400000 },
		{ "vctsxs",    970, 0x00400000 },
		{ "vrefp",     266, 0x00400000 },
		{ "vrefp(big)",266, 0x7f000000 },
		{ "vrsqrtefp", 330, 0x00400000 },
		{ "vexptefp",  394, 0x00400000 },
		{ "vlogefp",   458, 0x00400000 }
	};
	size_t i;
	uint32_t insn;

	/* normal operand, then denormal in non-Java mode, then in Java mode */
	buf += sprintf(buf, "denormal_ticks=");
	for (i = 0; i < sizeof(ops) / sizeof(ops[0]); i++)
	{
		/* vD = v3, vB = v2, and vA = v1 where there is one */
		insn = (4u << 26) | (3u << 21) | (2u << 11) | (uint32_t)ops[i].xo;
		if (ops[i].xo == 10 || ops[i].xo == 710)
			insn |= 1u << 16;
		buf += sprintf(buf, "%s%s:%u/%u/%u", i ? " " : "", ops[i].name,
			(unsigned)time_op(insn, 0x3f800000, 0),
			(unsigned)time_op(insn, ops[i].x, PR_VSCR_NJ),
			(unsigned)time_op(insn, ops[i].x, 0));
	}
	strcpy(buf, "\n");
}

static void ppc_describe(pr_backend *be, char *buf, size_t size)
{
	struct utsname u;
#ifdef __APPLE__
	char model[64] = "?";
	size_t len = sizeof(model);
	uint32_t subtype = 0, hz = 0;
	const char *cpu;

	(void)be;
	sysctlbyname("hw.model", model, &len, NULL, 0);
	model[sizeof(model) - 1] = 0;
	sysctl_int("hw.cpusubtype", &subtype);
	sysctl_int("hw.cpufrequency", &hz);
	switch (subtype)
	{
	case 9:   cpu = "750"; break;
	case 10:  cpu = "7400/7410"; break;
	case 11:  cpu = "745x"; break;
	case 100: cpu = "970"; break;
	default:  cpu = "other"; break;
	}
	uname(&u);
	if (size > 512)
		sprintf(buf, "machine=%s\ncpu=%s (subtype %d)\nmhz=%d\nos=%.32s %.32s\n",
			model, cpu, (int)subtype, (int)(hz / 1000000), u.sysname, u.release);
#else
	const char *plat = (const char *)getauxval(AT_PLATFORM);

	(void)be;
	uname(&u);
	if (size > 512)
		sprintf(buf, "cpu=%.32s\nos=%.32s %.32s\n", plat ? plat : "?", u.sysname, u.release);
#endif
	if (size > 1024 && have_altivec)
		describe_denormals(buf + strlen(buf));
}

pr_backend pr_backend_ppc =
{
	"ppc", "this PowerPC", ppc_init, ppc_run, ppc_describe, 0, 0, 0, 0, 0
};

#else

/* Not a PowerPC: init always fails. */
static int ppc_init(pr_backend *be)
{
	(void)be;
	return -1;
}

pr_backend pr_backend_ppc =
{
	"ppc", "this PowerPC", ppc_init, NULL, NULL, 0, 0, 0, 0, 0
};

#endif
