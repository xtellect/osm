	.text
	.globl	nop_killer_test
	.type	nop_killer_test, @function
nop_killer_test:
	movq	%rdi, %rax
	ret
	.size	nop_killer_test, .-nop_killer_test
