#ifndef TIGER_STDIO_H
#define TIGER_STDIO_H
#include <stddef.h>
typedef struct FILE FILE;
extern FILE *const stdout, *const stderr;
FILE  *fopen(const char *path, const char *mode);
int    fclose(FILE *f);
size_t fread(void *p, size_t size, size_t n, FILE *f);
size_t fwrite(const void *p, size_t size, size_t n, FILE *f);
int    fputs(const char *s, FILE *f);
int    putchar(int c);
int    puts(const char *s);
int    printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int    fprintf(FILE *f, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
int    sprintf(char *buf, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void   perror(const char *s);
int    remove(const char *path);
#endif
