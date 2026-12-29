/* Capture, compare, dump and list. */
#include <stdlib.h>
#include <string.h>
#include "internal.h"


void pr_default_options(pr_options *opt)
{
	memset(opt, 0, sizeof(*opt));
	opt->seed = 1;
	opt->nrandom = 256;
	opt->max_detail = 3;
}

static int run_test(pr_backend *be, pr_state *st, const pr_group *grp)
{
	st->mem_base = be->mem_base;
	return be->run(be, st, grp->insn, grp->ninsn);
}

/* Did the test leave usable results behind? */
static int has_results(const pr_backend *be, int trap)
{
	return trap == PR_TRAP_NONE ||
		(trap == PR_TRAP_ASSIST && (be->caps & PR_CAP_OS_ASSIST));
}

/* Can the backend load and store this operand at all? */
static int can_access(const pr_backend *be, const pr_desc *d)
{
	switch (d->cls)
	{
	case PR_VR:    return d->num < be->num_vr;
	case PR_GPR:   return (be->gpr_mask >> d->num) & 1;
	case PR_FPR:   return (be->fpr_mask >> d->num) & 1;
	case PR_FPSCR: return (be->caps & PR_CAP_FPU) != 0;
	case PR_VSCR:  return (be->caps & (PR_CAP_ALTIVEC | PR_CAP_VMX128)) != 0;
	}
	return (be->caps & PR_CAP_BASE) != 0;
}

/*
 * Looks for changes to anything that is not a declared output. Returns 0 if
 * there are none, otherwise describes the first one in buf.
 */
static int find_clobber(const pr_backend *be, const pr_group *grp,
	const pr_state *before, const pr_state *after, char *buf)
{
	static pr_state exp;
	uint8_t tmp[PR_MEM_SIZE];
	int i;

	exp = *before;
	for (i = 0; i < grp->nout; i++)
	{
		pr_load(after, &grp->out[i], tmp);
		pr_store(&exp, &grp->out[i], tmp);
	}
	for (i = 0; i < be->num_vr; i++)
		if (memcmp(exp.vr[i], after->vr[i], 16))
			return sprintf(buf, "v%d", i);
	for (i = 0; i < 32; i++)
	{
		if (((be->gpr_mask >> i) & 1) && exp.gpr[i] != after->gpr[i])
			return sprintf(buf, "r%d", i);
		if (((be->fpr_mask >> i) & 1) && memcmp(exp.fpr[i], after->fpr[i], 8))
			return sprintf(buf, "f%d", i);
	}
	if (exp.cr != after->cr)
		return sprintf(buf, "cr");
	if (exp.xer != after->xer)
		return sprintf(buf, "xer");
	if ((be->caps & (PR_CAP_ALTIVEC | PR_CAP_VMX128)) &&
	    ((exp.vscr ^ after->vscr) & (PR_VSCR_NJ | PR_VSCR_SAT)))
		return sprintf(buf, "vscr");
	if ((be->caps & PR_CAP_FPU) && exp.fpscr != after->fpscr)
		return sprintf(buf, "fpscr");
	if (memcmp(exp.mem, after->mem, PR_MEM_SIZE))
		return sprintf(buf, "memory");
	return 0;
}

/* ======================================================================
 * Generating tests: shared by capture and list
 * ====================================================================== */

typedef struct gen_ctx
{
	const pr_options *opt;
	pr_backend *be;             /* NULL when only listing */
	pr_file     file;
	uint8_t    *buf;            /* cases of the current group */
	size_t      len, cap;
	int         active, error;
	uint32_t    groups, cases, traps[8], unstable, clobbers;
	char        last[PR_NAME_LEN];
	uint32_t    last_cases, last_groups;
} gen_ctx;

static void list_flush(gen_ctx *c, const char *module)
{
	if (c->last[0])
		printf("  %-14s %-12s %6lu cases in %3lu groups\n", module, c->last,
			(unsigned long)c->last_cases, (unsigned long)c->last_groups);
	c->last[0] = 0;
	c->last_cases = c->last_groups = 0;
}

int pr_begin(pr_gen *g, const char *name, const char *variant, uint32_t insn, uint32_t flags)
{
	gen_ctx *c = (gen_ctx *)g->core;

	c->active = 0;
	if (c->error || (c->opt->only && !pr_match(c->opt->only, name)))
		return 0;
	memset(&g->grp, 0, sizeof(g->grp));
	strncpy(g->grp.module, g->mod->name, PR_NAME_LEN - 1);
	strncpy(g->grp.name, name, PR_NAME_LEN - 1);
	strncpy(g->grp.variant, variant, PR_NAME_LEN - 1);
	g->grp.flags = flags;
	g->grp.insn[0] = insn;
	g->grp.ninsn = 1;
	pr_seed(g, g->seed, g->mod->name, name, variant);
	pr_junk(g, &g->st);
	g->st.mem_base = c->be ? c->be->mem_base : 0;
	c->len = 0;
	c->active = 1;
	return 1;
}

static void bad_module(pr_gen *g, const char *why)
{
	fprintf(stderr, "ppcref: module %s, %s (%s): %s\n", g->grp.module, g->grp.name, g->grp.variant, why);
	exit(2);
}

void pr_add_insn(pr_gen *g, uint32_t insn)
{
	if (g->grp.ninsn == PR_MAX_INSN)
		bad_module(g, "too many instructions");
	g->grp.insn[g->grp.ninsn++] = insn;
}

static pr_desc *add_desc(pr_gen *g, int is_out, int cls, int num, int off, int len)
{
	pr_desc *list = is_out ? g->grp.out : g->grp.in;
	int *count = is_out ? &g->grp.nout : &g->grp.nin;
	gen_ctx *c = (gen_ctx *)g->core;
	pr_desc *d;
	int i;

	/* the same register in two operand fields is still only one input */
	for (i = 0; i < *count; i++)
		if (list[i].cls == cls && list[i].num == num && cls != PR_MEM)
			return &list[i];
	if (*count == PR_MAX_DESC)
		bad_module(g, "too many operands");
	d = &list[(*count)++];
	d->cls = (uint8_t)cls;
	d->num = (uint8_t)num;
	d->off = (uint16_t)off;
	d->len = (uint16_t)len;
	memset(d->mask, 0xff, sizeof(d->mask));
	if (cls == PR_VSCR)
		pr_put32(d->mask, PR_VSCR_NJ | PR_VSCR_SAT);
	if (c->be && !can_access(c->be, d))
		bad_module(g, "uses a register this backend cannot load");
	return d;
}

pr_desc *pr_in(pr_gen *g, int cls, int num)           { return add_desc(g, 0, cls, num, 0, 0); }
pr_desc *pr_out(pr_gen *g, int cls, int num)          { return add_desc(g, 1, cls, num, 0, 0); }
pr_desc *pr_in_mem(pr_gen *g, int off, int len)       { return add_desc(g, 0, PR_MEM, 0, off, len); }
pr_desc *pr_out_mem(pr_gen *g, int off, int len)      { return add_desc(g, 1, PR_MEM, 0, off, len); }

static uint8_t *load_all(const pr_state *st, const pr_desc *d, int n, uint8_t *p)
{
	int i;

	for (i = 0; i < n; i++)
	{
		pr_load(st, &d[i], p);
		p += prf_desc_size(&d[i]);
	}
	return p;
}

void pr_case(pr_gen *g)
{
	static pr_state after, again;
	gen_ctx *c = (gen_ctx *)g->core;
	const pr_group *grp = &g->grp;
	size_t size = prf_case_size(grp);
	size_t outsize;
	uint8_t *p, second[PR_MAX_DESC * PR_MEM_SIZE];
	char what[32];
	int trap;

	if (!c->active || c->error)
		return;
	g->grp.ncases++;
	if (!c->be)
		return;

	if (c->len + size > c->cap)
	{
		c->cap = (c->len + size) * 2 + 65536;
		c->buf = (uint8_t *)realloc(c->buf, c->cap);
		if (!c->buf)
		{
			fprintf(stderr, "ppcref: out of memory\n");
			exit(2);
		}
	}
	p = load_all(&g->st, grp->in, grp->nin, c->buf + c->len);

	after = g->st;
	trap = run_test(c->be, &after, grp);
	if (trap == PR_UNIMPL)
	{
		fprintf(stderr, "ppcref: backend %s cannot run %s, so it cannot capture\n", c->be->name, grp->name);
		c->error = 1;
		return;
	}
	pr_put32(p, (uint32_t)trap);
	p += 4;
	outsize = (size_t)(c->buf + c->len + size - p);
	c->traps[trap & 7]++;
	if (has_results(c->be, trap))
	{
		load_all(&after, grp->out, grp->nout, p);

		if (find_clobber(c->be, grp, &g->st, &after, what))
		{
			if (!c->clobbers++)
				printf("warning: %s (%s) changed %s, which is not one of its outputs\n",
					grp->name, grp->variant, what);
		}

		/* once more: the hardware should agree with itself */
		again = g->st;
		if (run_test(c->be, &again, grp) == trap)
			load_all(&again, grp->out, grp->nout, second);
		else
			second[0] = (uint8_t)~p[0];
		if (memcmp(p, second, outsize))
		{
			if (!c->unstable++)
				printf("warning: %s (%s) gave two different results for the same input\n",
					grp->name, grp->variant);
		}
	}
	else
		memset(p, 0, outsize);
	c->len += size;
}

void pr_end(pr_gen *g)
{
	gen_ctx *c = (gen_ctx *)g->core;

	if (!c->active || c->error || !g->grp.ncases)
		return;
	c->active = 0;
	c->groups++;
	c->cases += g->grp.ncases;
	if (c->be)
	{
		if (prf_write_group(&c->file, &g->grp, c->buf, c->len))
			c->error = 1;
		return;
	}
	if (strcmp(c->last, g->grp.name))
		list_flush(c, g->grp.module);
	strcpy(c->last, g->grp.name);
	c->last_cases += g->grp.ncases;
	c->last_groups++;
}

static void run_modules(gen_ctx *c)
{
	static pr_gen g;
	const pr_module *m;
	uint32_t cases;
	int i, ran = 0;

	memset(&g, 0, sizeof(g));
	g.core = c;
	g.seed = c->opt->seed;
	g.nrandom = c->opt->nrandom;
	for (i = 0; (m = pr_modules[i]) != NULL && !c->error; i++)
	{
		if (c->opt->module ? !pr_match(c->opt->module, m->name) : m->opt_in)
			continue;
		ran++;
		if (!c->be)
			printf("%s: %s%s\n", m->name, m->desc, m->opt_in ? " [only runs when asked for with -m]" : "");
		else if ((c->be->caps & m->caps) != m->caps)
		{
			printf("%-16s skipped, this machine does not support it\n", m->name);
			continue;
		}
		cases = c->cases;
		g.mod = m;
		m->generate(&g);
		if (!c->be)
			list_flush(c, m->name);
		else
			printf("%-16s %lu cases\n", m->name, (unsigned long)(c->cases - cases));
	}
	if (!ran)
	{
		fprintf(stderr, "ppcref: no module matches \"%s\"\n", c->opt->module ? c->opt->module : "");
		c->error = 1;
	}
}

int pr_list(const pr_options *opt)
{
	static gen_ctx c;

	memset(&c, 0, sizeof(c));
	c.opt = opt;
	run_modules(&c);
	if (c.error)
		return -1;
	printf("%lu cases in %lu groups\n", (unsigned long)c.cases, (unsigned long)c.groups);
	return 0;
}

int pr_capture(const char *path, pr_backend *be, const pr_options *opt)
{
	static gen_ctx c;
	char info[2048];
	size_t n;
	int i;

	memset(&c, 0, sizeof(c));
	c.opt = opt;
	c.be = be;

	sprintf(info, "ppcref=" PR_VERSION "\nbackend=%s\nseed=%lu\nrandom=%lu\n", be->name,
		(unsigned long)opt->seed, (unsigned long)opt->nrandom);
	n = strlen(info);
	if (be->describe)
		be->describe(be, info + n, sizeof(info) - n - 256);
	if (opt->note)
	{
		n = strlen(info);
		strcpy(info + n, "note=");
		strncat(info, opt->note, 200);
		strcat(info, "\n");
	}
	fputs(info, stdout);

	if (prf_create(&c.file, path, info))
		return -1;
	run_modules(&c);
	if (prf_close_write(&c.file))
		c.error = 1;
	free(c.buf);
	if (!c.error && !c.cases)
	{
		fprintf(stderr, "ppcref: nothing was captured\n");
		c.error = 1;
	}
	if (c.error)
	{
		remove(path);
		return -1;
	}
	printf("%lu cases in %lu groups written to %s\n", (unsigned long)c.cases, (unsigned long)c.groups, path);
	for (i = 1; i < 8; i++)
		if (c.traps[i])
			printf("  %lu ended in: %s\n", (unsigned long)c.traps[i], pr_trap_name(i));
	if (c.unstable)
		printf("  WARNING: %lu gave different results when run twice\n", (unsigned long)c.unstable);
	if (c.clobbers)
		printf("  WARNING: %lu changed something that is not recorded\n", (unsigned long)c.clobbers);
	return 0;
}

/* ======================================================================
 * Replaying a reference file. None of this needs the modules.
 * ====================================================================== */

static int selected(const pr_group *g, const pr_options *opt)
{
	return (!opt->module || pr_match(opt->module, g->module)) &&
		(!opt->only || pr_match(opt->only, g->name));
}

static void print_group(const pr_group *g)
{
	int i;

	printf("%s", g->name);
	if (g->variant[0])
		printf(" (%s)", g->variant);
	printf(" ");
	for (i = 0; i < g->ninsn; i++)
		printf(" %08lx", (unsigned long)g->insn[i]);
}

/* One operand, 32 bytes to a line. */
static void print_operand(const char *title, const pr_desc *d, const uint8_t *p)
{
	size_t i, n = prf_desc_size(d);
	char name[16];

	pr_desc_name(d, name);
	for (i = 0; i < n; i += 32)
	{
		printf("    %-4s %-8s ", i ? "" : title, i ? "" : name);
		pr_print_hex(stdout, p + i, (n - i < 32) ? n - i : 32);
		printf("\n");
	}
}

static void print_operands(const char *title, const pr_desc *d, int n, const uint8_t *p)
{
	int i;

	for (i = 0; i < n; i++)
	{
		print_operand(title, &d[i], p);
		p += prf_desc_size(&d[i]);
	}
}

/* Compares one output; returns 1 if it is acceptable. */
static int output_ok(const pr_desc *d, const uint8_t *want, const uint8_t *got, const pr_options *opt)
{
	size_t i, n = prf_desc_size(d);

	for (i = 0; i < n; i++)
		if ((want[i] ^ got[i]) & (opt->strict ? 0xff : d->mask[i]))
			break;
	if (i == n)
		return 1;
	return opt->loose && d->est && pr_within_estimate(d->est, want, got);
}

typedef struct tally
{
	char     name[PR_NAME_LEN];
	uint32_t pass, fail, unimpl, skipped;
} tally;

static void print_tally(const tally *t, int verbose)
{
	if (!t->name[0] || (!t->fail && !verbose))
		return;
	printf("%-12s %s %6lu passed", t->name, t->fail ? "FAIL" : t->pass ? "ok  " : "--  ",
		(unsigned long)t->pass);
	if (t->fail)
		printf(", %lu failed", (unsigned long)t->fail);
	if (t->unimpl)
		printf(", %lu unimplemented", (unsigned long)t->unimpl);
	if (t->skipped)
		printf(", %lu skipped", (unsigned long)t->skipped);
	printf("\n");
}

int pr_compare(const char *path, pr_backend *be, const pr_options *opt, pr_result *res)
{
	static pr_group grp;
	static pr_gen g;            /* only for its random numbers */
	static pr_state before, after;
	pr_file f;
	pr_result r;
	tally t;
	const uint8_t *p, *in, *want;
	uint8_t got[PR_MAX_DESC][PR_MEM_SIZE];
	char *info = NULL, what[32];
	uint32_t n;
	int i, ok[PR_MAX_DESC], allok, trap, want_trap, status, usable;

	memset(&r, 0, sizeof(r));
	memset(&t, 0, sizeof(t));
	if (prf_open(&f, path, &info))
	{
		prf_close_read(&f);
		return -1;
	}
	printf("Reference %s:\n%s", path, info);
	printf("Comparing with backend %s\n\n", be->name);
	free(info);

	while ((status = prf_read_group(&f, &grp, &p)) > 0)
	{
		if (!selected(&grp, opt))
			continue;
		if (strcmp(t.name, grp.name))
		{
			print_tally(&t, opt->verbose);
			memset(&t, 0, sizeof(t));
			strcpy(t.name, grp.name);
		}
		r.groups++;
		r.cases += grp.ncases;

		usable = 1;
		for (i = 0; i < grp.nin; i++)
			usable &= can_access(be, &grp.in[i]);
		for (i = 0; i < grp.nout; i++)
			usable &= can_access(be, &grp.out[i]);
		if (!usable)
		{
			t.unimpl += grp.ncases;
			r.unimpl += grp.ncases;
			continue;
		}

		pr_seed(&g, 1, grp.module, grp.name, grp.variant);
		pr_junk(&g, &before);
		before.mem_base = be->mem_base;

		for (n = 0; n < grp.ncases; n++)
		{
			in = p;
			for (i = 0; i < grp.nin; i++)
			{
				pr_store(&before, &grp.in[i], p);
				p += prf_desc_size(&grp.in[i]);
			}
			want_trap = (int)pr_get32(p);
			p += 4;
			want = p;
			for (i = 0; i < grp.nout; i++)
				p += prf_desc_size(&grp.out[i]);

			if (want_trap == PR_TRAP_ASSIST && opt->no_assist)
			{
				t.skipped++;
				r.skipped++;
				continue;
			}

			after = before;
			trap = run_test(be, &after, &grp);
			if (trap == PR_UNIMPL)
			{
				t.unimpl++;
				r.unimpl++;
				continue;
			}

			allok = (trap == want_trap);
			what[0] = 0;
			if (allok && has_results(be, trap))
			{
				const uint8_t *w = want;

				for (i = 0; i < grp.nout; i++)
				{
					pr_load(&after, &grp.out[i], got[i]);
					ok[i] = output_ok(&grp.out[i], w, got[i], opt);
					allok &= ok[i];
					w += prf_desc_size(&grp.out[i]);
				}
				if (find_clobber(be, &grp, &before, &after, what))
					allok = 0;
			}
			if (allok)
			{
				t.pass++;
				r.pass++;
				continue;
			}
			t.fail++;
			r.fail++;
			if (t.fail > opt->max_detail)
				continue;

			print_group(&grp);
			printf(" case %lu\n", (unsigned long)n);
			print_operands("in", grp.in, grp.nin, in);
			if (trap != want_trap)
			{
				printf("    trap want: %s\n", pr_trap_name(want_trap));
				printf("         got:  %s\n", pr_trap_name(trap));
				continue;
			}
			for (i = 0; i < grp.nout; i++)
			{
				if (!ok[i])
				{
					print_operand("want", &grp.out[i], want);
					print_operand("got", &grp.out[i], got[i]);
				}
				want += prf_desc_size(&grp.out[i]);
			}
			if (what[0])
				printf("    %s was changed, but should not have been\n", what);
		}
	}
	print_tally(&t, opt->verbose);
	prf_close_read(&f);
	if (status < 0)
		return -1;
	if (!r.cases)
	{
		fprintf(stderr, "ppcref: nothing in %s matches\n", path);
		return -1;
	}

	printf("\n%lu cases: %lu passed, %lu failed", (unsigned long)r.cases,
		(unsigned long)r.pass, (unsigned long)r.fail);
	if (r.unimpl)
		printf(", %lu unimplemented", (unsigned long)r.unimpl);
	if (r.skipped)
		printf(", %lu skipped", (unsigned long)r.skipped);
	printf("\n");
	if (res)
		*res = r;
	return 0;
}

int pr_dump(const char *path, const pr_options *opt, int with_cases)
{
	static pr_group grp;
	pr_file f;
	const uint8_t *p;
	char *info = NULL;
	uint32_t n;
	size_t insize, size;
	int i, status, trap;

	if (prf_open(&f, path, &info))
	{
		prf_close_read(&f);
		return -1;
	}
	fputs(info, stdout);
	free(info);
	while ((status = prf_read_group(&f, &grp, &p)) > 0)
	{
		if (!with_cases || !selected(&grp, opt))
			continue;
		print_group(&grp);
		printf(" %lu cases\n", (unsigned long)grp.ncases);
		size = prf_case_size(&grp);
		for (i = 0, insize = 0; i < grp.nin; i++)
			insize += prf_desc_size(&grp.in[i]);
		for (n = 0; n < grp.ncases; n++, p += size)
		{
			printf("  case %lu\n", (unsigned long)n);
			print_operands("in", grp.in, grp.nin, p);
			trap = (int)pr_get32(p + insize);
			if (trap)
				printf("    trap %s\n", pr_trap_name(trap));
			if (trap == PR_TRAP_NONE || trap == PR_TRAP_ASSIST)
				print_operands("out", grp.out, grp.nout, p + insize + 4);
		}
	}
	if (status == 0)
		printf("%lu cases in %lu groups\n", (unsigned long)f.cases, (unsigned long)f.groups);
	prf_close_read(&f);
	return status;
}
