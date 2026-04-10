	.text
	.globl	rat_demo
	.type	rat_demo, @function
rat_demo:
	# Partial write to %al followed by full read of %rax. Classic RAT
	# stall. The pass should insert `xorl %eax, %eax` before the mov.
	# %rax is untouched earlier in the block (no parent ref) so the
	# fix is safe.
	movb	$5, %al
	addq	$1, %rax        # reads + writes %rax — the merge stall
	ret
	.size	rat_demo, .-rat_demo

	.globl	rat_unsafe
	.type	rat_unsafe, @function
rat_unsafe:
	# Parent IS read earlier in the block — the upper bits are live,
	# so the pass MUST refuse to insert xor.
	addq	%rsi, %rax     # uses %rax — upper bits are now live
	movb	$5, %al
	addq	$1, %rax
	ret
	.size	rat_unsafe, .-rat_unsafe
