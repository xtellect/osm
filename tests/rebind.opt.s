	.text
	.globl	chain_test
	.type	chain_test, @function
chain_test:
	# A function whose body never touches %r10 or %r11.
	# Two independent chains on %rax — the first one is rebindable.
	movq	%rdi, %r11
	addq	%rsi, %r11
	movq	%r8,  %rax     # chain 2 starts — chain terminator
	imulq	%rdx, %r11
	movq	%r11, %rcx
	addq	%r9,  %rax     # chain 2 use
	ret
	.size	chain_test, .-chain_test
