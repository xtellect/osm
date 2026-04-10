	.text
	.globl	strength_test
	.type	strength_test, @function
strength_test:
	# Each imul writes a different dest register to prevent DCE
	leaq (%rdi,%rdi,2), %rax
	leaq (%rsi,%rsi,4), %rbx
	leaq (%rdx,%rdx,8), %rcx
	leaq (,%r8,8), %r9
	addq	%rbx, %rax
	addq	%rcx, %rax
	addq	%r9, %rax
	ret
	.size	strength_test, .-strength_test
