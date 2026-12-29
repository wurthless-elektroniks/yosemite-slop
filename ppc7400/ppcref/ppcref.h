/*
 * ppcref - PowerPC instruction reference capture and compare
 *
 * Everything a module, a backend or a host program needs. Written in C89 plus
 * <stdint.h>, so that it builds with Apple gcc 4.0 on Mac OS X 10.4, and safe
 * to include from C++.
 */
#ifndef PPCREF_H
#define PPCREF_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PR_VERSION      "1.0"

/* ---- limits ------------------------------------------------------------ */

#define PR_NUM_VR       128     /* 32 for AltiVec, 128 for VMX128 */
#define PR_MEM_SIZE     256     /* test memory, in bytes */
#define PR_MEM_ALIGN    128     /* alignment every backend must give it */
#define PR_MAX_INSN     4       /* instruction words per test */
#define PR_MAX_DESC     12      /* inputs, or outputs, per test */
#define PR_NAME_LEN     48

/* ---- machine state ------------------------------------------------------ */

/*
 * VRs, FPRs and memory are bytes in PowerPC (big-endian) order on every host:
 * vr[n][0] is the leftmost byte, bits 0-7. The rest are plain host integers.
 */
typedef struct pr_state
{
	uint8_t  vr[PR_NUM_VR][16];
	uint8_t  fpr[32][8];
	uint32_t gpr[32];
	uint32_t cr;
	uint32_t xer;
	uint32_t vscr;
	uint32_t fpscr;
	uint8_t  mem[PR_MEM_SIZE];
	uint32_t mem_base;          /* address of mem[0] as the CPU sees it */
} pr_state;

#define PR_VSCR_NJ      0x00010000u
#define PR_VSCR_SAT     0x00000001u

/* ---- outcome of running a test ------------------------------------------ */

enum
{
	PR_UNIMPL       = -1,       /* backend cannot run this instruction */
	PR_TRAP_NONE    = 0,
	PR_TRAP_ILLEGAL = 1,        /* illegal or privileged instruction */
	PR_TRAP_SEGV    = 2,
	PR_TRAP_BUS     = 3,
	PR_TRAP_FPE     = 4,
	PR_TRAP_TRAP    = 5,
	PR_TRAP_ASSIST  = 6         /* AltiVec assist (vector 0x1600) */
};

/* ---- backends: things that can execute an instruction -------------------- */

#define PR_CAP_BASE     0x0001u /* GPRs, CR, XER, memory */
#define PR_CAP_FPU      0x0002u
#define PR_CAP_ALTIVEC  0x0004u
#define PR_CAP_VMX128   0x0008u
/* The OS finishes an assisted instruction, so its results can be compared. */
#define PR_CAP_OS_ASSIST 0x0100u

typedef struct pr_backend
{
	const char *name;
	const char *desc;

	/* Returns 0 if usable here. Fills in the fields below. */
	int  (*init)(struct pr_backend *be);

	/*
	 * Executes ninsn instruction words on *st, updating it in place.
	 * Returns a PR_TRAP_ code, or PR_UNIMPL.
	 */
	int  (*run)(struct pr_backend *be, pr_state *st, const uint32_t *insn, int ninsn);

	/* Writes "key=value" lines describing the machine. May be NULL. */
	void (*describe)(struct pr_backend *be, char *buf, size_t size);

	uint32_t caps;
	uint32_t mem_base;          /* PR_MEM_ALIGN aligned */

	/*
	 * Registers that run() really loads and stores. They are filled with junk
	 * before each test and checked for unexpected changes afterwards.
	 */
	int      num_vr;
	uint32_t gpr_mask;          /* bit n = GPRn */
	uint32_t fpr_mask;
} pr_backend;

extern pr_backend *const pr_backends[];     /* NULL terminated */

/* ---- operands ----------------------------------------------------------- */

enum
{
	PR_VR = 1, PR_GPR, PR_FPR, PR_CR, PR_XER, PR_VSCR, PR_FPSCR, PR_MEM
};

#define PR_D_MEMREL     0x01    /* GPR value is relative to mem_base */

/* How far an estimate may be from the exact value (used by compare -loose). */
enum
{
	PR_EST_NONE = 0,
	PR_EST_F32_REL12,           /* 4 floats, relative error 1/4096 */
	PR_EST_F32_REL4,            /* 4 floats, relative error 1/16 */
	PR_EST_F32_ABS5,            /* 4 floats, absolute error 1/32 */
	PR_EST_F64_REL8,            /* double, relative error 1/256 */
	PR_EST_F64_REL5             /* double, relative error 1/32 */
};

typedef struct pr_desc
{
	uint8_t  cls;               /* PR_VR ... */
	uint8_t  num;               /* register number */
	uint8_t  flags;             /* PR_D_ */
	uint8_t  est;               /* PR_EST_, outputs only */
	uint16_t off, len;          /* PR_MEM only */
	uint8_t  mask[PR_MEM_SIZE]; /* outputs only: bits the architecture defines */
} pr_desc;

/* ---- test groups: one instruction encoding, many cases -------------------- */

#define PR_G_JAVA       0x0001u /* runs with VSCR[NJ] = 0 */
#define PR_G_UNDEF      0x0002u /* result is architecturally undefined */
#define PR_G_RESERVED   0x0004u /* reserved encoding */

typedef struct pr_group
{
	char     module[PR_NAME_LEN];
	char     name[PR_NAME_LEN];     /* mnemonic */
	char     variant[PR_NAME_LEN];
	uint32_t flags;
	uint32_t insn[PR_MAX_INSN];
	int      ninsn;
	int      nin, nout;
	pr_desc  in[PR_MAX_DESC];
	pr_desc  out[PR_MAX_DESC];
	uint32_t ncases;
} pr_group;

/* ---- modules: generators of test groups ---------------------------------- */

typedef struct pr_gen pr_gen;

typedef struct pr_module
{
	const char *name;
	const char *desc;
	uint32_t    caps;               /* what it needs from the backend */
	int         opt_in;             /* only run when named with -m */
	void      (*generate)(pr_gen *g);
} pr_module;

extern const pr_module *const pr_modules[]; /* NULL terminated */

/*
 * A module's generate() does this for every encoding it tests:
 *
 *   if (pr_begin(g, "vaddubm", "", insn, 0)) {
 *       pr_in(g, PR_VR, 1);  pr_in(g, PR_VR, 2);
 *       pr_out(g, PR_VR, 3);
 *       for (...) {
 *           fill g->st.vr[1] and g->st.vr[2];
 *           pr_case(g);
 *       }
 *       pr_end(g);
 *   }
 *
 * pr_begin() returns 0 if the group is filtered out, and seeds the random
 * numbers from the group's name, so a filtered run makes the same cases.
 * Any register the test reads must be declared as an input: everything else
 * holds junk that is not recorded.
 */
struct pr_gen
{
	pr_state  st;                   /* set the declared inputs here */
	uint32_t  nrandom;              /* random cases per full group (-n) */

	/* private to the core */
	const pr_module *mod;
	pr_group  grp;
	uint32_t  rng[4];
	uint32_t  seed;
	void     *core;
};

int      pr_begin(pr_gen *g, const char *name, const char *variant, uint32_t insn, uint32_t flags);
void     pr_add_insn(pr_gen *g, uint32_t insn);
pr_desc *pr_in(pr_gen *g, int cls, int num);
pr_desc *pr_in_mem(pr_gen *g, int off, int len);
pr_desc *pr_out(pr_gen *g, int cls, int num);
pr_desc *pr_out_mem(pr_gen *g, int off, int len);
void     pr_case(pr_gen *g);
void     pr_end(pr_gen *g);

/* ---- random numbers and test values --------------------------------------- */

uint32_t pr_rand(pr_gen *g);
uint32_t pr_randn(pr_gen *g, uint32_t n);   /* 0 .. n-1 */

/* Element types. pr_edges() returns the awkward values for a type. */
enum { PR_E8, PR_E16, PR_E32, PR_EF32, PR_ECVT, PR_EPIX, PR_NUM_E };

int             pr_elem_size(int type);     /* in bytes */
const uint32_t *pr_edges(int type, int *count);
uint32_t        pr_rand_elem(pr_gen *g, int type);
void            pr_rand_bytes(pr_gen *g, uint8_t *p, size_t n);
void            pr_rand_vec(pr_gen *g, uint8_t *v, int type);
void            pr_put(uint8_t *v, int type, int lane, uint32_t val);
uint32_t        pr_get(const uint8_t *v, int type, int lane);

void     pr_put32(uint8_t *p, uint32_t v);  /* big-endian */
uint32_t pr_get32(const uint8_t *p);

/* ---- the three commands ----------------------------------------------------- */

typedef struct pr_options
{
	const char *module;             /* NULL = all that are not opt-in */
	const char *only;               /* mnemonic pattern, * and ?, or NULL */
	const char *note;               /* free text stored in the file */
	uint32_t    seed;
	uint32_t    nrandom;
	int         strict;             /* also compare undefined bits */
	int         loose;              /* accept estimates within tolerance */
	int         no_assist;          /* skip cases that needed an assist */
	int         verbose;
	uint32_t    max_detail;         /* failures shown per instruction */
} pr_options;

typedef struct pr_result
{
	uint32_t groups, cases;
	uint32_t pass, fail, unimpl, skipped;
} pr_result;

void pr_default_options(pr_options *opt);

/* All return 0 on success, or -1 after printing why not. */
int  pr_capture(const char *path, pr_backend *be, const pr_options *opt);
int  pr_compare(const char *path, pr_backend *be, const pr_options *opt, pr_result *res);
int  pr_dump(const char *path, const pr_options *opt, int with_cases);
int  pr_list(const pr_options *opt);

const char *pr_trap_name(int trap);

#ifdef __cplusplus
}
#endif

#endif
