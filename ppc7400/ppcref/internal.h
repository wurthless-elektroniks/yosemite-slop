/* Shared between the core files; modules and backends do not need this. */
#ifndef PPCREF_INTERNAL_H
#define PPCREF_INTERNAL_H

#include "ppcref.h"

/* refile.c: the reference file. Layout described in FORMAT.md. */

typedef struct pr_file
{
	FILE    *fp;
	const char *path;
	uint8_t *buf;               /* current block */
	size_t   len, cap, pos;
	uint32_t groups, cases;     /* totals so far */
} pr_file;

int  prf_create(pr_file *f, const char *path, const char *info);
int  prf_open(pr_file *f, const char *path, char **info);
int  prf_close_write(pr_file *f);
void prf_close_read(pr_file *f);

/* Block being built or read. */
void prf_reset(pr_file *f);
void prf_append(pr_file *f, const void *data, size_t len);
int  prf_write_group(pr_file *f, const pr_group *g, const uint8_t *cases, size_t len);
/* 1 = got a group, 0 = clean end of file, -1 = error (already printed). */
int  prf_read_group(pr_file *f, pr_group *g, const uint8_t **cases);

size_t   prf_case_size(const pr_group *g);
size_t   prf_desc_size(const pr_desc *d);
uint32_t pr_crc32(uint32_t crc, const void *data, size_t len);

/* state.c */
void pr_load(const pr_state *st, const pr_desc *d, uint8_t *out);
void pr_store(pr_state *st, const pr_desc *d, const uint8_t *in);
int  pr_match(const char *pattern, const char *str);
void pr_seed(pr_gen *g, uint32_t seed, const char *a, const char *b, const char *c);
void pr_junk(pr_gen *g, pr_state *st);
int  pr_within_estimate(int est, const uint8_t *a, const uint8_t *b);
void pr_print_hex(FILE *fp, const uint8_t *p, size_t len);
void pr_desc_name(const pr_desc *d, char *buf);

#endif
