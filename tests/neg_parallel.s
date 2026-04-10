	.text

	# NEGATIVE: function writes to a global via RIP-relative addressing.
	# The purity proof MUST reject this — parallelizing would cause a data race.
	.globl	writes_global
	.type	writes_global, @function
writes_global:
	pushq	%rbp
	movq	%rsp, %rbp
	movq	%rdi, global_var(%rip)
	movq	%rdi, %rax
	popq	%rbp
	ret
	.size	writes_global, .-writes_global

	.globl	neg_parallel_test
	.type	neg_parallel_test, @function
neg_parallel_test:
	pushq	%rbx
	# Call pair that looks parallelizable but callee writes a global
	movq	$10, %rdi
	call	writes_global
	movq	%rax, %rbx
	movq	$20, %rdi
	call	writes_global
	addq	%rbx, %rax
	popq	%rbx
	ret
	.size	neg_parallel_test, .-neg_parallel_test

	.data
global_var:
	.quad	0
