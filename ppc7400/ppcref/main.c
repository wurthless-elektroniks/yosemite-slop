/* Command line. */
#include <stdlib.h>
#include <string.h>
#include "ppcref.h"

static int usage(void)
{
	int i;

	fprintf(stderr,
		"ppcref " PR_VERSION " - PowerPC instruction reference capture and compare\n"
		"\n"
		"  ppcref capture FILE [options]   run the tests here and record the results\n"
		"  ppcref compare FILE [options]   run a recording here and check the results\n"
		"  ppcref dump FILE [options]      print a recording\n"
		"  ppcref info FILE                check a recording and print where it is from\n"
		"  ppcref list [options]           list the tests\n"
		"\n");
	fprintf(stderr,
		"  -m MODULE     only this module (* and ? match)\n"
		"  -i NAME       only this instruction (* and ? match)\n"
		"  -b BACKEND    what runs the instructions:\n");
	for (i = 0; pr_backends[i]; i++)
		fprintf(stderr, "                  %-6s %s\n", pr_backends[i]->name, pr_backends[i]->desc);
	fprintf(stderr,
		"\n"
		"capture:\n"
		"  -n COUNT      random cases per instruction, besides the fixed ones (256)\n"
		"  -s SEED       seed for the random cases (1)\n"
		"  -note TEXT    text to store in the file\n"
		"\n");
	fprintf(stderr,
		"compare:\n"
		"  -v            also list the instructions that passed\n"
		"  -d COUNT      failures to show in detail per instruction (3)\n"
		"  -strict       also compare results that the architecture leaves undefined\n"
		"  -loose        accept estimates that are within the architecture's tolerance\n"
		"  -noassist     skip cases where the hardware raised an AltiVec assist\n"
		"\n"
		"compare exits with 0 if nothing failed, 1 if something did, 2 on an error.\n");
	return 2;
}

static uint32_t number(const char *s)
{
	char *end;
	unsigned long v = strtoul(s, &end, 0);

	if (*end || !*s)
	{
		fprintf(stderr, "ppcref: \"%s\" is not a number\n", s);
		exit(2);
	}
	return (uint32_t)v;
}

static pr_backend *open_backend(const char *name)
{
	int i;

	for (i = 0; pr_backends[i]; i++)
	{
		if (name && strcmp(name, pr_backends[i]->name))
			continue;
		if (!pr_backends[i]->init(pr_backends[i]))
			return pr_backends[i];
	}
	if (name)
		fprintf(stderr, "ppcref: backend %s is not available here\n", name);
	else
		fprintf(stderr, "ppcref: no backend is available here\n");
	return NULL;
}

int main(int argc, char **argv)
{
	const char *cmd, *file = NULL, *backend = NULL, *a;
	pr_options opt;
	pr_result res;
	pr_backend *be;
	int i;

	if (argc < 2)
		return usage();
	cmd = argv[1];
	pr_default_options(&opt);
	for (i = 2; i < argc; i++)
	{
		a = argv[i];
		if (a[0] != '-')
		{
			if (file)
				return usage();
			file = a;
		}
		else if (!strcmp(a, "-v"))          opt.verbose = 1;
		else if (!strcmp(a, "-strict"))     opt.strict = 1;
		else if (!strcmp(a, "-loose"))      opt.loose = 1;
		else if (!strcmp(a, "-noassist"))   opt.no_assist = 1;
		else if (i + 1 == argc)             return usage();
		else if (!strcmp(a, "-m"))          opt.module = argv[++i];
		else if (!strcmp(a, "-i"))          opt.only = argv[++i];
		else if (!strcmp(a, "-b"))          backend = argv[++i];
		else if (!strcmp(a, "-n"))          opt.nrandom = number(argv[++i]);
		else if (!strcmp(a, "-s"))          opt.seed = number(argv[++i]);
		else if (!strcmp(a, "-d"))          opt.max_detail = number(argv[++i]);
		else if (!strcmp(a, "-note"))       opt.note = argv[++i];
		else                                return usage();
	}

	if (!strcmp(cmd, "list"))
		return pr_list(&opt) ? 2 : 0;
	if (!file)
		return usage();
	if (!strcmp(cmd, "dump") || !strcmp(cmd, "info"))
		return pr_dump(file, &opt, cmd[0] == 'd') ? 2 : 0;
	if (strcmp(cmd, "capture") && strcmp(cmd, "compare"))
		return usage();

	be = open_backend(backend);
	if (!be)
		return 2;
	if (!strcmp(cmd, "capture"))
		return pr_capture(file, be, &opt) ? 2 : 0;
	if (pr_compare(file, be, &opt, &res))
		return 2;
	return res.fail ? 1 : 0;
}
