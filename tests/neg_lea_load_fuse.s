	.text
	.globl	neg_lea_load_fuse_test
	.type	neg_lea_load_fuse_test, @function
neg_lea_load_fuse_test:
	# NEGATIVE: %rcx is live after the load (used by addq).
	# lea_load_fuse MUST NOT fire.
	leaq	8(%rdi,%rsi,4), %rcx
	movq	(%rcx), %rax
	addq	%rcx, %rax
	ret
	.size	neg_lea_load_fuse_test, .-neg_lea_load_fuse_test
