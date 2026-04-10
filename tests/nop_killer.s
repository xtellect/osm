	.text
	.globl	nop_killer_test
	.type	nop_killer_test, @function
nop_killer_test:
	nop
	movq	%rdi, %rax
	nop
	nop
	xchg	%rax, %rax
	ret
	.size	nop_killer_test, .-nop_killer_test
