	.text
	.globl	chain_test
	.type	chain_test, @function
chain_test:
	# A function whose body never touches %r10 or %r11.
	# Two independent chains on %rax — the first one is rebindable.
	movq	%rdi, %rax     # chain 1 starts (fresh write — does not read %rax)
	addq	%rsi, %rax     # chain 1 use
	imulq	%rdx, %rax     # chain 1 use
	movq	%rax, %rcx     # chain 1 final use (reads %rax)
	movq	%r8,  %rax     # chain 2 starts — chain terminator
	addq	%r9,  %rax     # chain 2 use
	ret
	.size	chain_test, .-chain_test
