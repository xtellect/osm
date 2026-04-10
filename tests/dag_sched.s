	.text
	.globl	dag_demo
	.type	dag_demo, @function
dag_demo:
	# A basic block with two long independent chains plus an unrelated
	# load. The naive serial order is below; the DAG scheduler should
	# interleave them so the critical path goes first.
	#
	# Chain A (4 deps): rax = ((rdi*3) + rsi) ^ rdx
	# Chain B (3 deps): rcx = (r8 + r9) - r10
	# Load   (1 step): r11 = (mem)
	imulq	$3, %rdi, %rax    # A1: rax = rdi*3
	movq	(%r12), %r11      # L1: r11 = mem (independent)
	addq	%rsi, %rax        # A2: rax += rsi   (depends on A1)
	addq	%r8, %r9          # B1: r9 += r8     (independent of A)
	xorq	%rdx, %rax        # A3: rax ^= rdx   (depends on A2)
	subq	%r10, %r9         # B2: r9 -= r10    (depends on B1)
	addq	%r9, %rax         # JOIN
	addq	%r11, %rax        # consumes L1
	ret
	.size	dag_demo, .-dag_demo
