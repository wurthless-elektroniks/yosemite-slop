/* The modules and backends that are built in. Add new ones here. */
#include "ppcref.h"

extern const pr_module pr_mod_ppc, pr_mod_altivec, pr_mod_altivec_rsv, pr_mod_dense;
extern pr_backend pr_backend_ppc, pr_backend_emu;

const pr_module *const pr_modules[] =
{
	&pr_mod_ppc,
	&pr_mod_altivec,
	&pr_mod_altivec_rsv,
	&pr_mod_dense,
	NULL
};

/* The first one whose init() succeeds is the default. */
pr_backend *const pr_backends[] =
{
	&pr_backend_ppc,
	&pr_backend_emu,
	NULL
};
