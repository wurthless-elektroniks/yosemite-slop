/* Reading and writing reference files. See FORMAT.md for the layout. */
#include <stdlib.h>
#include <string.h>
#include "internal.h"

#define FILE_MAGIC      0x50505246u     /* "PPRF" */
#define FILE_VERSION    1u
#define TAG_GROUP       0x47525550u     /* "GRUP" */
#define TAG_END         0x454e4421u     /* "END!" */
#define MAX_BLOCK       0x08000000u

uint32_t pr_crc32(uint32_t crc, const void *data, size_t len)
{
	static uint32_t table[256];
	const uint8_t *p = (const uint8_t *)data;
	uint32_t c;
	int i, j;

	if (!table[1])
	{
		for (i = 255; i >= 0; i--)
		{
			c = (uint32_t)i;
			for (j = 0; j < 8; j++)
				c = (c & 1) ? (c >> 1) ^ 0xedb88320u : c >> 1;
			table[i] = c;
		}
	}
	crc = ~crc;
	while (len--)
		crc = table[(crc ^ *p++) & 0xff] ^ (crc >> 8);
	return ~crc;
}

size_t prf_desc_size(const pr_desc *d)
{
	switch (d->cls)
	{
	case PR_VR:  return 16;
	case PR_FPR: return 8;
	case PR_MEM: return d->len;
	default:     return 4;
	}
}

/* Inputs, then the trap code, then outputs. */
size_t prf_case_size(const pr_group *g)
{
	size_t n = 4;
	int i;

	for (i = 0; i < g->nin; i++)
		n += prf_desc_size(&g->in[i]);
	for (i = 0; i < g->nout; i++)
		n += prf_desc_size(&g->out[i]);
	return n;
}

/* ---- block buffer ---- */

static void reserve(pr_file *f, size_t need)
{
	size_t cap = f->cap ? f->cap : 65536;
	uint8_t *p;

	if (need <= f->cap)
		return;
	while (cap < need)
		cap *= 2;
	p = (uint8_t *)realloc(f->buf, cap);
	if (!p)
	{
		fprintf(stderr, "ppcref: out of memory\n");
		exit(2);
	}
	f->buf = p;
	f->cap = cap;
}

void prf_reset(pr_file *f)
{
	f->len = f->pos = 0;
}

void prf_append(pr_file *f, const void *data, size_t len)
{
	reserve(f, f->len + len);
	memcpy(f->buf + f->len, data, len);
	f->len += len;
}

static void put8(pr_file *f, unsigned v)
{
	uint8_t b = (uint8_t)v;
	prf_append(f, &b, 1);
}

static void put32(pr_file *f, uint32_t v)
{
	uint8_t b[4];
	pr_put32(b, v);
	prf_append(f, b, 4);
}

static void put_str(pr_file *f, const char *s)
{
	size_t n = strlen(s);
	put8(f, (unsigned)n);
	prf_append(f, s, n);
}

static int write_error(pr_file *f)
{
	fprintf(stderr, "ppcref: cannot write %s\n", f->path);
	return -1;
}

static int write_block(pr_file *f, uint32_t tag)
{
	uint8_t head[12];

	pr_put32(head, tag);
	pr_put32(head + 4, (uint32_t)f->len);
	pr_put32(head + 8, pr_crc32(0, f->buf, f->len));
	if (fwrite(head, 1, 12, f->fp) != 12 ||
	    (f->len && fwrite(f->buf, 1, f->len, f->fp) != f->len))
		return write_error(f);
	return 0;
}

/* ---- writing ---- */

int prf_create(pr_file *f, const char *path, const char *info)
{
	uint8_t head[8];

	memset(f, 0, sizeof(*f));
	f->path = path;
	f->fp = fopen(path, "wb");
	if (!f->fp)
		return write_error(f);
	pr_put32(head, FILE_MAGIC);
	pr_put32(head + 4, FILE_VERSION);
	if (fwrite(head, 1, 8, f->fp) != 8)
		return write_error(f);
	prf_append(f, info, strlen(info));
	return write_block(f, 0x494e464fu);     /* "INFO" */
}

int prf_write_group(pr_file *f, const pr_group *g, const uint8_t *cases, size_t len)
{
	const pr_desc *d;
	int i;

	prf_reset(f);
	put_str(f, g->module);
	put_str(f, g->name);
	put_str(f, g->variant);
	put32(f, g->flags);
	put32(f, g->ncases);
	put8(f, (unsigned)g->ninsn);
	put8(f, (unsigned)g->nin);
	put8(f, (unsigned)g->nout);
	for (i = 0; i < g->ninsn; i++)
		put32(f, g->insn[i]);
	for (i = 0; i < g->nin + g->nout; i++)
	{
		d = (i < g->nin) ? &g->in[i] : &g->out[i - g->nin];
		put8(f, d->cls);
		put8(f, d->num);
		put8(f, d->flags);
		put8(f, d->est);
		put32(f, ((uint32_t)d->off << 16) | d->len);
		if (i >= g->nin)
			prf_append(f, d->mask, prf_desc_size(d));
	}
	prf_append(f, cases, len);
	f->groups++;
	f->cases += g->ncases;
	return write_block(f, TAG_GROUP);
}

int prf_close_write(pr_file *f)
{
	int err;

	prf_reset(f);
	put32(f, f->groups);
	put32(f, f->cases);
	err = write_block(f, TAG_END);
	if (fclose(f->fp) && !err)
		err = write_error(f);
	free(f->buf);
	return err;
}

/* ---- reading ---- */

static int read_error(pr_file *f, const char *why)
{
	fprintf(stderr, "ppcref: %s: %s\n", f->path, why);
	return -1;
}

static int read_block(pr_file *f, uint32_t *tag)
{
	uint8_t head[12];
	uint32_t len;

	if (fread(head, 1, 12, f->fp) != 12)
		return read_error(f, "file is truncated");
	*tag = pr_get32(head);
	len = pr_get32(head + 4);
	if (len > MAX_BLOCK)
		return read_error(f, "file is damaged (bad block length)");
	prf_reset(f);
	reserve(f, (size_t)len + 1);
	if (len && fread(f->buf, 1, len, f->fp) != len)
		return read_error(f, "file is truncated");
	f->len = len;
	if (pr_crc32(0, f->buf, len) != pr_get32(head + 8))
		return read_error(f, "file is damaged (checksum mismatch)");
	return 0;
}

int prf_open(pr_file *f, const char *path, char **info)
{
	uint8_t head[8];
	uint32_t tag;

	memset(f, 0, sizeof(*f));
	f->path = path;
	f->fp = fopen(path, "rb");
	if (!f->fp)
		return read_error(f, "cannot open file");
	if (fread(head, 1, 8, f->fp) != 8 || pr_get32(head) != FILE_MAGIC)
		return read_error(f, "not a ppcref reference file");
	if (pr_get32(head + 4) != FILE_VERSION)
		return read_error(f, "made by a different version of ppcref");
	if (read_block(f, &tag))
		return -1;
	f->buf[f->len] = 0;
	*info = (char *)malloc(f->len + 1);
	if (!*info)
		return read_error(f, "out of memory");
	memcpy(*info, f->buf, f->len + 1);
	return 0;
}

void prf_close_read(pr_file *f)
{
	if (f->fp)
		fclose(f->fp);
	free(f->buf);
	f->fp = NULL;
	f->buf = NULL;
}

/* These return zeros past the end; the caller checks f->pos once at the end. */
static unsigned get8(pr_file *f)
{
	return (f->pos < f->len) ? f->buf[f->pos++] : (f->pos++, 0u);
}

static uint32_t get32(pr_file *f)
{
	uint32_t v = 0;
	int i;

	for (i = 0; i < 4; i++)
		v = (v << 8) | get8(f);
	return v;
}

static void get_str(pr_file *f, char *s)
{
	unsigned i, n = get8(f), c;

	for (i = 0; i < n; i++)
	{
		c = get8(f);
		if (i < PR_NAME_LEN - 1)
			*s++ = (char)c;
	}
	*s = 0;
}

static int desc_ok(const pr_desc *d)
{
	switch (d->cls)
	{
	case PR_VR:  return d->num < PR_NUM_VR;
	case PR_GPR:
	case PR_FPR: return d->num < 32;
	case PR_MEM: return d->len && (unsigned)d->off + d->len <= PR_MEM_SIZE;
	case PR_CR: case PR_XER: case PR_VSCR: case PR_FPSCR: return 1;
	}
	return 0;
}

int prf_read_group(pr_file *f, pr_group *g, const uint8_t **cases)
{
	uint32_t tag, v;
	size_t j, size;
	pr_desc *d;
	int i;

	if (read_block(f, &tag))
		return -1;
	if (tag == TAG_END)
	{
		if (get32(f) != f->groups || get32(f) != f->cases)
			return read_error(f, "file is damaged (groups are missing)");
		return 0;
	}
	if (tag != TAG_GROUP)
		return read_error(f, "file is damaged (unknown block)");

	memset(g, 0, sizeof(*g));
	get_str(f, g->module);
	get_str(f, g->name);
	get_str(f, g->variant);
	g->flags = get32(f);
	g->ncases = get32(f);
	g->ninsn = (int)get8(f);
	g->nin = (int)get8(f);
	g->nout = (int)get8(f);
	if (g->ninsn < 1 || g->ninsn > PR_MAX_INSN || g->nin > PR_MAX_DESC || g->nout > PR_MAX_DESC)
		return read_error(f, "file is damaged (bad group)");
	for (i = 0; i < g->ninsn; i++)
		g->insn[i] = get32(f);
	for (i = 0; i < g->nin + g->nout; i++)
	{
		d = (i < g->nin) ? &g->in[i] : &g->out[i - g->nin];
		d->cls = (uint8_t)get8(f);
		d->num = (uint8_t)get8(f);
		d->flags = (uint8_t)get8(f);
		d->est = (uint8_t)get8(f);
		v = get32(f);
		d->off = (uint16_t)(v >> 16);
		d->len = (uint16_t)v;
		if (!desc_ok(d))
			return read_error(f, "file is damaged (bad operand)");
		if (i >= g->nin)
			for (j = 0; j < prf_desc_size(d); j++)
				d->mask[j] = (uint8_t)get8(f);
	}
	size = prf_case_size(g);
	if (f->pos > f->len || (f->len - f->pos) / size != g->ncases || (f->len - f->pos) % size)
		return read_error(f, "file is damaged (bad case data)");
	*cases = f->buf + f->pos;
	f->groups++;
	f->cases += g->ncases;
	return 1;
}
