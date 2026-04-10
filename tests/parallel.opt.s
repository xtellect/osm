	.text
	.globl	slow_fn
	.type	slow_fn, @function
slow_fn:
	# A deliberately slow leaf function. Returns its arg unchanged
	# after a busy-loop proportional to ~250M iterations.
	movq	%rdi, %rax
	movq	$250000000, %rcx
	.p2align 4
.Lspin:
	decq	%rcx
	jne	.Lspin
	ret
	.size	slow_fn, .-slow_fn

	.globl	run_pair
	.type	run_pair, @function
run_pair:
	# The function osm --parallel will rewrite. Two calls to
	# slow_fn with constant args, result1 saved to %rbx, combined
	# with result2 via add. Returns 10+20 = 30.
	pushq	%rbx
	movq	$10, %rsi
	movq	$20, %rdx
	leaq	slow_fn(%rip), %rdi
	subq	$16, %rsp
	movq	%rsp, %rcx
	leaq	8(%rsp), %r8
	call	osm_pair
	movq	(%rsp), %rbx
	movq	8(%rsp), %rax
	addq	$16, %rsp
	addq	%rbx, %rax
	popq	%rbx
	ret
	.size	run_pair, .-run_pair
