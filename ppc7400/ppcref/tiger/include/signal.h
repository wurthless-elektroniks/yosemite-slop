#ifndef TIGER_SIGNAL_H
#define TIGER_SIGNAL_H
/* Values from xnu-792, bsd/sys/signal.h */
typedef unsigned int sigset_t;
typedef int sig_atomic_t;
#define SIGILL      4
#define SIGTRAP     5
#define SIGFPE      8
#define SIGBUS      10
#define SIGSEGV     11
#define SIG_DFL     ((void (*)(int))0)
#define SA_NODEFER  0x0010
struct sigaction
{
	void   (*sa_handler)(int);
	sigset_t sa_mask;
	int      sa_flags;
};
int   sigaction(int sig, const struct sigaction *sa, struct sigaction *old);
void (*signal(int sig, void (*handler)(int)))(int);
#define sigemptyset(set) (*(set) = 0)
#endif
