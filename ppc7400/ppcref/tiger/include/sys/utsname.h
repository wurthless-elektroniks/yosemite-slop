#ifndef TIGER_UTSNAME_H
#define TIGER_UTSNAME_H
struct utsname { char sysname[64], release[64]; };
int uname(struct utsname *u);
#endif
