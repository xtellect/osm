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
	leaq	-1(%rdi), %rdi       # arg1 = n - 1
	call	fib_test             # call 1
	movq	%rax, %r12           # save result1 to callee-saved %r12
	leaq	-2(%rbx), %rdi       # arg2 = n - 2 (reads %rbx, NOT %rax/%r12)
	call	fib_test             # call 2
	addq	%r12, %rax           # combine = result1 + result2
	popq	%r12
	popq	%rbx
	ret
.Lbase:
	# Slow leaf: busy-loop ~10M iters then return n.
	movq	%rdi, %rax
	movq	$10000000, %rcx
.Lspin:
	subq	$1, %rcx
	jne	.Lspin
	ret
	.size	fib_test, .-fib_test
