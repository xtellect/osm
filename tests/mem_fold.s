	.text
	.globl	mem_fold_test
	.type	mem_fold_test, @function
mem_fold_test:
	# movq (%rdi), %rcx ; addq %rcx, %rax  with %rcx dead after
	# → addq (%rdi), %rax  (micro-fused, 1 fused-domain uop)
	movq	(%rdi), %rcx
	addq	%rcx, %rax
	ret
	.size	mem_fold_test, .-mem_fold_test
