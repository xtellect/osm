	.text
	.globl	lea_load_fuse_test
	.type	lea_load_fuse_test, @function
lea_load_fuse_test:
	# leaq 8(%rdi,%rsi,4), %rcx ; movq (%rcx), %rax  with %rcx dead
	# → movq 8(%rdi,%rsi,4), %rax
	movq	8(%rdi,%rsi,4), %rax
	ret
	.size	lea_load_fuse_test, .-lea_load_fuse_test
