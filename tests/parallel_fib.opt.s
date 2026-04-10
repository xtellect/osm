	.text
	.globl	fib_test
	.type	fib_test, @function
fib_test:
	# Recursive divide-and-conquer with a deliberately slow leaf so the
	# parallel speedup is measurable. Two recursive self-calls whose
	# args are computed via lea from a callee-saved register holding n.
	cmpq	$1, %rdi
	jle	.Lbase
	pushq	%rbx
	pushq	%r12
	movq	%rdi, %rbx          # save n to callee-saved %rbx
	subq	$24, %rsp
	leaq	-1(%rdi), %rsi
	leaq	-2(%rbx), %rdx
	leaq	fib_test(%rip), %rdi
	movq	%rsp, %rcx
	leaq	8(%rsp), %r8
	call	osm_pair
	movq	(%rsp), %r12
	movq	8(%rsp), %rax
	addq	$24, %rsp
	addq	%r12, %rax           # combine = result1 + result2
	popq	%r12
	popq	%rbx
	ret
.Lbase:
	# Slow leaf: busy-loop ~10M iters then return n.
	movq	%rdi, %rax
	movq	$10000000, %rcx
	.p2align 4
.Lspin:
	decq	%rcx
	jne	.Lspin
	ret
	.size	fib_test, .-fib_test
