#ifndef TIGER_STDLIB_H
#define TIGER_STDLIB_H
#include <stddef.h>
void *malloc(size_t n);
void *realloc(void *p, size_t n);
void  free(void *p);
void  exit(int code) __attribute__((noreturn));
unsigned long strtoul(const char *s, char **end, int base);
#endif
