#ifndef TIGER_MMAN_H
#define TIGER_MMAN_H
#include <stddef.h>
/* Values from xnu-792, bsd/sys/mman.h */
#define PROT_READ   1
#define PROT_WRITE  2
#define PROT_EXEC   4
#define MAP_PRIVATE 0x0002
#define MAP_ANON    0x1000
#define MAP_FAILED  ((void *)-1)
/* anonymous memory only, so the 64-bit offset is always 0 */
void *mmap(void *addr, size_t len, int prot, int flags, int fd, int off);
int   munmap(void *addr, size_t len);
#endif
