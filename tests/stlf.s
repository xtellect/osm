	.text
	.globl	stlf_same_width
	.type	stlf_same_width, @function
stlf_same_width:
	# Store-then-load same width same reg: load deleted entirely
	movq	%rdi, -8(%rsp)
	movq	-8(%rsp), %rdi  # -> deleted
	addq	%rdi, %rax
	ret
	.size	stlf_same_width, .-stlf_same_width

	.globl	stlf_different_reg
	.type	stlf_different_reg, @function
stlf_different_reg:
	# Same width, different dst reg: rewrite to reg-reg mov
	movq	%rdi, -16(%rsp)
	movq	-16(%rsp), %rax # -> movq %rdi, %rax
	ret
	.size	stlf_different_reg, .-stlf_different_reg

	.globl	stlf_width_mismatch
	.type	stlf_width_mismatch, @function
stlf_width_mismatch:
	# 64-bit store, 32-bit load of same address — the worst kind
	# of STLF stall. Rewrite as %edi -> %eax (reg bypass).
	movq	%rdi, -24(%rsp)
	movl	-24(%rsp), %eax # -> movl %edi, %eax
	ret
	.size	stlf_width_mismatch, .-stlf_width_mismatch

	.globl	stlf_unsafe_wider_load
	.type	stlf_unsafe_wider_load, @function
stlf_unsafe_wider_load:
	# 32-bit store, 64-bit load: load reads bytes outside the store.
	# Must NOT rewrite.
	movl	%edi, -32(%rsp)
	movq	-32(%rsp), %rax # must stay
	ret
	.size	stlf_unsafe_wider_load, .-stlf_unsafe_wider_load
