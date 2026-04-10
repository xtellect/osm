	.text
	# Aggregation: sum N int64s from an array.
	# Pattern: indexed-mode load inside a hot loop with a back-branch.
	# Exercises: pass_prefetch_indexed (stride-aware, scale=8),
	# pass_align_loops (loop header alignment),
	# pass_dag_schedule (interleaving load + accumulate),
	# pass_add2inc (sub $1, %rcx -> dec %rcx if CF dead).
	.globl	sum_array
	.type	sum_array, @function
sum_array:
	# %rdi = base, %rsi = N
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	testq	%rsi, %rsi
	je	.Lsa_done
.Lsa_loop:
	movq	(%rdi,%rcx,8), %r8
	addq	%r8, %rax
	addq	$1, %rcx
	cmpq	%rsi, %rcx
	jne	.Lsa_loop
.Lsa_done:
	ret
	.size	sum_array, .-sum_array

	# Aggregation: dot product of two int64 arrays.
	# Two indexed loads sharing an index — exercises multi-load
	# prefetch (currently only the first load gets a prefetch).
	.globl	dot_product
	.type	dot_product, @function
dot_product:
	# %rdi = a, %rsi = b, %rdx = N
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	testq	%rdx, %rdx
	je	.Ldp_done
.Ldp_loop:
	movq	(%rdi,%rcx,8), %r8
	movq	(%rsi,%rcx,8), %r9
	imulq	%r9, %r8
	addq	%r8, %rax
	addq	$1, %rcx
	cmpq	%rdx, %rcx
	jne	.Ldp_loop
.Ldp_done:
	ret
	.size	dot_product, .-dot_product

	# Min/max reduction with a branch — exercises pass_branch_to_cmov
	# (the conditional update should rewrite to cmov).
	.globl	min_array
	.type	min_array, @function
min_array:
	# %rdi = base, %rsi = N (assumed >= 1)
	movq	(%rdi), %rax
	movl	$1, %ecx
	cmpq	$1, %rsi
	jle	.Lmin_done
.Lmin_loop:
	movq	(%rdi,%rcx,8), %r8
	cmpq	%r8, %rax
	jle	.Lmin_skip
	movq	%r8, %rax
.Lmin_skip:
	addq	$1, %rcx
	cmpq	%rsi, %rcx
	jne	.Lmin_loop
.Lmin_done:
	ret
	.size	min_array, .-min_array
