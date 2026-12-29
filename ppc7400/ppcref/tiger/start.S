/*
 * Entry point, system calls, signals and setjmp for Mac OS X 10.4 on PowerPC.
 * The kernel side of all this is in xnu-792: bsd/kern/kern_exec.c (initial
 * stack), bsd/dev/ppc/systemcalls.c and bsd/dev/ppc/unix_signal.c.
 */
	.text

/* The kernel leaves r1 pointing at argc, argv[0], ... argv[argc-1], 0 */
	.globl	_start
_start:
	mr	3,1
	clrrwi	1,1,4
	li	0,0
	stwu	0,-64(1)
	mtlr	0
	bl	tiger_start
	trap

/*
 * int tiger_syscall(int number, a, b, c, d, e, f, g)
 * Returns the result, or minus the error number. On success the kernel skips
 * the instruction after sc; on failure it does not.
 */
	.globl	tiger_syscall
tiger_syscall:
	mr	0,3
	mr	3,4
	mr	4,5
	mr	5,6
	mr	6,7
	mr	7,8
	mr	8,9
	mr	9,10
	li	10,0
	sc
	b	1f
	blr
1:	neg	3,3
	blr

/* Entered from the kernel: r3 handler, r4 style, r5 signal, r6 info, r7 context */
	.globl	tiger_sigtramp
tiger_sigtramp:
	mr	30,4
	mr	31,7
	mtctr	3
	mr	3,5
	bctrl
	li	0,184			/* sigreturn(context, style) */
	mr	3,31
	mr	4,30
	sc
	trap
	trap

	.globl	tiger_setjmp
tiger_setjmp:
	stw	1,0(3)
	stw	2,4(3)
	stmw	13,8(3)			/* 19 registers, up to offset 84 */
	mflr	0
	stw	0,84(3)
	mfcr	0
	stw	0,88(3)
	.irp	n,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
	stfd	\n,96+(\n-14)*8(3)
	.endr
	li	3,0
	blr

	.globl	siglongjmp
siglongjmp:
	lwz	1,0(3)
	lwz	2,4(3)
	lmw	13,8(3)
	lwz	0,84(3)
	mtlr	0
	lwz	0,88(3)
	mtcr	0
	.irp	n,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
	lfd	\n,96+(\n-14)*8(3)
	.endr
	cmpwi	4,0
	mr	3,4
	bnelr
	li	3,1
	blr

	.section .note.GNU-stack,"",@progbits
