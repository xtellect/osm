	.text
	.globl	harvest_demo
	.type	harvest_demo, @function
harvest_demo:
	# A function with the textbook frame-pointer prologue/epilogue,
	# but the body never uses %rbp as a frame base. r10 and r11 are
	# used elsewhere in the block, so the rebinder can't pick them
	# for the chain — it must fall through to %rbp.
	pushq	%rbp
	movq	%rsp, %rbp     # dead — body never uses %rbp
	# Pre-existing uses of r10 and r11 force the rebinder to harvest %rbp.
	movq	%rdi, %r10
	movq	%rsi, %r11
	addq	%r10, %r11
	# Chain on %rax that the block-local rebinder will fire on.
	movq	%rdi, %rax     # fresh write to %rax
	addq	%rsi, %rax     # chain use
	imulq	%rdx, %rax     # chain use
	movq	%rax, %rcx     # chain use
	movq	%r8, %rax      # chain terminator
	addq	%r9, %rax
	addq	%r11, %rax     # use of r11 result
	popq	%rbp
	ret
	.size	harvest_demo, .-harvest_demo
