/*
 * The few C library functions that ppcref uses, on top of Mac OS X 10.4 system
 * calls. This is what lets the program be built without Apple's SDK.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/sysctl.h>
#include <sys/utsname.h>

int  tiger_syscall(int number, ...);
void tiger_sigtramp(void);
int  main(int argc, char **argv);

/* Numbers from xnu-792, bsd/kern/syscalls.master */
#define SYS_exit        1
#define SYS_read        3
#define SYS_write       4
#define SYS_open        5
#define SYS_close       6
#define SYS_unlink      10
#define SYS_sigaction   46
#define SYS_munmap      73
#define SYS_mmap        197
#define SYS_sysctl      202

#define O_RDONLY        0x0000
#define O_WRONLY        0x0001
#define O_CREAT         0x0200
#define O_TRUNC         0x0400

#define EINTR           4

static int last_error;

/* ---- memory and strings ---- */

void *memcpy(void *d, const void *s, size_t n)
{
	uint8_t *p = d;
	const uint8_t *q = s;

	if (!(((size_t)p | (size_t)q) & 3))
		for (; n >= 4; n -= 4, p += 4, q += 4)
			*(uint32_t *)(void *)p = *(const uint32_t *)(const void *)q;
	while (n--)
		*p++ = *q++;
	return d;
}

void *memset(void *d, int c, size_t n)
{
	uint8_t *p = d;

	while (n--)
		*p++ = (uint8_t)c;
	return d;
}

int memcmp(const void *a, const void *b, size_t n)
{
	const uint8_t *p = a, *q = b;

	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

size_t strlen(const char *s)
{
	const char *p = s;

	while (*p)
		p++;
	return (size_t)(p - s);
}

int strcmp(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return (uint8_t)*a - (uint8_t)*b;
}

char *strcpy(char *d, const char *s)
{
	memcpy(d, s, strlen(s) + 1);
	return d;
}

char *strncpy(char *d, const char *s, size_t n)
{
	size_t i;

	for (i = 0; i < n && s[i]; i++)
		d[i] = s[i];
	for (; i < n; i++)
		d[i] = 0;
	return d;
}

char *strncat(char *d, const char *s, size_t n)
{
	char *p = d + strlen(d);

	while (n-- && *s)
		*p++ = *s++;
	*p = 0;
	return d;
}

char *strcat(char *d, const char *s)
{
	strcpy(d + strlen(d), s);
	return d;
}

unsigned long strtoul(const char *s, char **end, int base)
{
	const char *start = s;
	unsigned long v = 0;
	int digit, any = 0;

	if (!base)
		base = (s[0] == '0' && (s[1] | 32) == 'x') ? 16 : (s[0] == '0') ? 8 : 10;
	if (base == 16 && s[0] == '0' && (s[1] | 32) == 'x')
		s += 2;
	for (;; s++, any = 1)
	{
		digit = (*s >= '0' && *s <= '9') ? *s - '0' :
			((*s | 32) >= 'a' && (*s | 32) <= 'z') ? (*s | 32) - 'a' + 10 : 99;
		if (digit >= base)
			break;
		v = v * (unsigned long)base + (unsigned long)digit;
	}
	if (end)
		*end = (char *)(size_t)(any ? s : start);
	return v;
}

/* ---- heap: each block is its own mapping, as there are only a few ---- */

void *mmap(void *addr, size_t len, int prot, int flags, int fd, int off)
{
	int r = tiger_syscall(SYS_mmap, addr, len, prot, flags, fd, 0, off);

	/* no error number is this large, and no mapping starts in the last page */
	if (r < 0 && r > -4096)
	{
		last_error = -r;
		return MAP_FAILED;
	}
	return (void *)(size_t)r;
}

int munmap(void *addr, size_t len)
{
	return tiger_syscall(SYS_munmap, addr, len) < 0 ? -1 : 0;
}

#define HEAP_HEADER 16

void *malloc(size_t n)
{
	size_t total = (n + HEAP_HEADER + 4095) & ~(size_t)4095;
	size_t *p;

	if (total < n)
		return NULL;
	p = mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (p == MAP_FAILED)
		return NULL;
	*p = total;
	return (char *)p + HEAP_HEADER;
}

void free(void *ptr)
{
	size_t *p;

	if (ptr)
	{
		p = (size_t *)(void *)((char *)ptr - HEAP_HEADER);
		munmap(p, *p);
	}
}

void *realloc(void *ptr, size_t n)
{
	size_t old;
	void *p;

	if (!ptr)
		return malloc(n);
	old = *(size_t *)(void *)((char *)ptr - HEAP_HEADER) - HEAP_HEADER;
	if (n <= old)
		return ptr;
	p = malloc(n);
	if (p)
	{
		memcpy(p, ptr, old);
		free(ptr);
	}
	return p;
}

/* ---- files ---- */

struct FILE
{
	int    fd, writing, error;
	size_t len;
	char   buf[8192];
};

static FILE out_file = { 1, 1, 0, 0, "" }, err_file = { 2, 1, 0, 0, "" };
FILE *const stdout = &out_file, *const stderr = &err_file;

static int write_all(FILE *f, const char *p, size_t n)
{
	int r;

	while (n && !f->error)
	{
		r = tiger_syscall(SYS_write, f->fd, p, n);
		if (r == -EINTR)
			continue;
		if (r <= 0)
		{
			last_error = -r;
			f->error = 1;
			break;
		}
		p += r;
		n -= (size_t)r;
	}
	return f->error;
}

static int flush(FILE *f)
{
	size_t n = f->len;

	f->len = 0;
	return write_all(f, f->buf, n);
}

FILE *fopen(const char *path, const char *mode)
{
	int writing = (mode[0] == 'w');
	int fd = tiger_syscall(SYS_open, path, writing ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY, 0644);
	FILE *f;

	if (fd < 0)
	{
		last_error = -fd;
		return NULL;
	}
	f = malloc(sizeof(*f));
	if (!f)
	{
		tiger_syscall(SYS_close, fd);
		return NULL;
	}
	f->fd = fd;             /* the rest is zero, being a fresh mapping */
	f->writing = writing;
	return f;
}

int fclose(FILE *f)
{
	int err = f->writing ? flush(f) : 0;

	if (tiger_syscall(SYS_close, f->fd) < 0)
		err = 1;
	free(f);
	return err ? -1 : 0;
}

size_t fwrite(const void *p, size_t size, size_t n, FILE *f)
{
	size_t len = size * n;

	if (f->len + len > sizeof(f->buf))
		flush(f);
	if (len > sizeof(f->buf))
		write_all(f, p, len);
	else
	{
		memcpy(f->buf + f->len, p, len);
		f->len += len;
	}
	return f->error ? 0 : n;
}

/* Reads go straight to the kernel; ppcref reads whole blocks anyway. */
size_t fread(void *p, size_t size, size_t n, FILE *f)
{
	size_t len = size * n, got = 0;
	int r;

	while (got < len)
	{
		r = tiger_syscall(SYS_read, f->fd, (char *)p + got, len - got);
		if (r == -EINTR)
			continue;
		if (r <= 0)
			break;
		got += (size_t)r;
	}
	return size ? got / size : 0;
}

int remove(const char *path)
{
	return tiger_syscall(SYS_unlink, path) < 0 ? -1 : 0;
}

/* ---- printf: %d %u %x %s %c %%, with flags - and 0, width, precision and l ---- */

typedef struct sink { FILE *f; char *buf; int count; } sink;

static void emit(sink *s, const char *p, size_t n)
{
	if (s->f)
		fwrite(p, 1, n, s->f);
	else
	{
		memcpy(s->buf + s->count, p, n);
		s->buf[(size_t)s->count + n] = 0;
	}
	s->count += (int)n;
}

static void pad(sink *s, char c, int n)
{
	while (n-- > 0)
		emit(s, &c, 1);
}

static void format(sink *s, const char *fmt, va_list ap)
{
	char num[16], c;
	const char *p, *start;
	int left, zero, width, prec, len, neg;
	unsigned long v, base;

	for (;;)
	{
		for (start = fmt; *fmt && *fmt != '%'; fmt++)
			;
		emit(s, start, (size_t)(fmt - start));
		if (!*fmt++)
			return;
		left = zero = width = neg = 0;
		prec = -1;
		for (;; fmt++)
		{
			if (*fmt == '-')      left = 1;
			else if (*fmt == '0') zero = 1;
			else break;
		}
		while (*fmt >= '0' && *fmt <= '9')
			width = width * 10 + *fmt++ - '0';
		if (*fmt == '.')
			for (prec = 0, fmt++; *fmt >= '0' && *fmt <= '9'; fmt++)
				prec = prec * 10 + *fmt - '0';
		while (*fmt == 'l')
			fmt++;
		c = *fmt++;
		switch (c)
		{
		case 's':
			p = va_arg(ap, const char *);
			for (len = 0; (prec < 0 || len < prec) && p[len]; len++)
				;
			zero = 0;
			break;
		case 'd':
		case 'u':
		case 'x':
			v = va_arg(ap, unsigned long);  /* int and long are the same size */
			if (c == 'd' && (long)v < 0)
			{
				neg = 1;
				v = 0 - v;
			}
			base = (c == 'x') ? 16 : 10;
			p = num + sizeof(num);
			do
				*(char *)(size_t)--p = "0123456789abcdef"[v % base];
			while ((v /= base) != 0);
			len = (int)(num + sizeof(num) - p);
			break;
		case 'c':
			num[0] = (char)va_arg(ap, int);
			p = num;
			len = 1;
			break;
		default:
			num[0] = c;
			p = num;
			len = 1;
			break;
		}
		width -= len + neg;
		if (!left && !zero)
			pad(s, ' ', width);
		if (neg)
			emit(s, "-", 1);
		if (!left && zero)
			pad(s, '0', width);
		emit(s, p, (size_t)len);
		if (left)
			pad(s, ' ', width);
	}
}

int fprintf(FILE *f, const char *fmt, ...)
{
	sink s = { NULL, NULL, 0 };
	va_list ap;

	s.f = f;
	if (f == stderr)
		flush(stdout);      /* keep the two in order */
	va_start(ap, fmt);
	format(&s, fmt, ap);
	va_end(ap);
	if (f == stderr)
		flush(f);
	return s.count;
}

int printf(const char *fmt, ...)
{
	sink s = { NULL, NULL, 0 };
	va_list ap;

	s.f = stdout;
	va_start(ap, fmt);
	format(&s, fmt, ap);
	va_end(ap);
	return s.count;
}

int sprintf(char *buf, const char *fmt, ...)
{
	sink s = { NULL, NULL, 0 };
	va_list ap;

	s.buf = buf;
	buf[0] = 0;
	va_start(ap, fmt);
	format(&s, fmt, ap);
	va_end(ap);
	return s.count;
}

int fputs(const char *s, FILE *f)
{
	size_t n = strlen(s);

	return fwrite(s, 1, n, f) == n ? 0 : -1;
}

int putchar(int c)
{
	char ch = (char)c;

	fwrite(&ch, 1, 1, stdout);
	return c;
}

int puts(const char *s)
{
	fputs(s, stdout);
	return putchar('\n');
}

void perror(const char *s)
{
	fprintf(stderr, "%s: error %d\n", s, last_error);
}

/* ---- signals ---- */

/* What the kernel takes: unlike the C library's, it includes a trampoline. */
struct kernel_sigaction
{
	void   (*handler)(int);
	void   (*tramp)(void);
	sigset_t mask;
	int      flags;
};

int sigaction(int sig, const struct sigaction *sa, struct sigaction *old)
{
	struct kernel_sigaction k;

	k.handler = sa->sa_handler;
	k.tramp = tiger_sigtramp;
	k.mask = sa->sa_mask;
	k.flags = sa->sa_flags;
	return tiger_syscall(SYS_sigaction, sig, &k, old) < 0 ? -1 : 0;
}

void (*signal(int sig, void (*handler)(int)))(int)
{
	struct sigaction sa;

	sa.sa_handler = handler;
	sa.sa_mask = 0;
	sa.sa_flags = 0;
	sigaction(sig, &sa, NULL);
	return NULL;
}

/* ---- system information ---- */

int sysctlbyname(const char *name, void *old, size_t *oldlen, void *new_, size_t newlen)
{
	int lookup[2] = { 0, 3 };       /* sysctl.name2oid */
	int oid[14];
	size_t len = sizeof(oid);

	if (tiger_syscall(SYS_sysctl, lookup, 2, oid, &len, name, strlen(name)) < 0)
		return -1;
	return tiger_syscall(SYS_sysctl, oid, len / sizeof(int), old, oldlen, new_, newlen) < 0 ? -1 : 0;
}

int uname(struct utsname *u)
{
	int mib[2] = { 1, 1 };          /* kern.ostype */
	size_t len = sizeof(u->sysname) - 1;

	memset(u, 0, sizeof(*u));
	tiger_syscall(SYS_sysctl, mib, 2, u->sysname, &len, NULL, 0);
	mib[1] = 2;                     /* kern.osrelease */
	len = sizeof(u->release) - 1;
	tiger_syscall(SYS_sysctl, mib, 2, u->release, &len, NULL, 0);
	return 0;
}

/* ---- start and end ---- */

void exit(int code)
{
	flush(stdout);
	tiger_syscall(SYS_exit, code);
	for (;;)
		;
}

void tiger_start(int *stack);
void tiger_start(int *stack)
{
	exit(main(stack[0], (char **)(void *)(stack + 1)));
}
