	.text
	.globl	neg_mem_fold_test
	.type	neg_mem_fold_test, @function
neg_mem_fold_test:
	# NEGATIVE: %rcx is still live after the addq (used by movq).
	# mem_fold MUST NOT fold because %rcx would be lost.
	movq	(%rdi), %rcx
	addq	%rcx, %rax
	movq	%rcx, %rdx
	ret
	.size	neg_mem_fold_test, .-neg_mem_fold_test
