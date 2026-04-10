	.text
	.globl	strength_test
	.type	strength_test, @function
strength_test:
	# Each imul writes a different dest register to prevent DCE
	imulq	$3, %rdi, %rax
	imulq	$5, %rsi, %rbx
	imulq	$9, %rdx, %rcx
	imulq	$8, %r8, %r9
	addq	%rbx, %rax
	addq	%rcx, %rax
	addq	%r9, %rax
	ret
	.size	strength_test, .-strength_test
