	.text
	.globl	stlf_intervening
	.type	stlf_intervening, @function
stlf_intervening:
	# Store-then-load with benign intervening instructions. The
	# extended pass should still bypass the load.
	movq	%rdi, -16(%rsp)
	addq	%rsi, %rcx       # benign: doesn't touch %rdi or memory
	xorq	%r8, %r9         # benign
	movq	-16(%rsp), %rax  # -> mov %rdi, %rax (bypass load)
	ret
	.size	stlf_intervening, .-stlf_intervening

	.globl	stlf_blocked_by_mem_write
	.type	stlf_blocked_by_mem_write, @function
stlf_blocked_by_mem_write:
	# Memory write between store and load — must NOT bypass.
	movq	%rdi, -24(%rsp)
	movq	%rsi, -8(%rsp)   # MEMORY WRITE — could alias!
	movq	-24(%rsp), %rax  # must stay (we can't prove no-alias)
	ret
	.size	stlf_blocked_by_mem_write, .-stlf_blocked_by_mem_write

	.globl	stlf_blocked_by_src_overwrite
	.type	stlf_blocked_by_src_overwrite, @function
stlf_blocked_by_src_overwrite:
	# Source register overwritten between store and load — must NOT bypass.
	movq	%rdi, -32(%rsp)
	movq	%rsi, %rdi       # CHANGED %rdi
	movq	-32(%rsp), %rax  # must stay (the OLD %rdi is in memory only)
	ret
	.size	stlf_blocked_by_src_overwrite, .-stlf_blocked_by_src_overwrite
