#ifndef TIGER_SETJMP_H
#define TIGER_SETJMP_H
/* r1, r2, r13-r31, LR, CR, padding, f14-f31. Signal masks are not saved. */
typedef unsigned int sigjmp_buf[24 + 36] __attribute__((aligned(8)));
int  tiger_setjmp(sigjmp_buf env) __attribute__((returns_twice));
void siglongjmp(sigjmp_buf env, int val) __attribute__((noreturn));
#define sigsetjmp(env, savemask) tiger_setjmp(env)
#endif
