#ifndef TIGER_SYSCTL_H
#define TIGER_SYSCTL_H
#include <stddef.h>
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *new_, size_t newlen);
#endif
