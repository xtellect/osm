	.text
	.globl	neg_cmov_test
	.type	neg_cmov_test, @function
neg_cmov_test:
	# NEGATIVE: if/else diamond with memory source in the branch.
	# cmov cannot take an immediate operand, so branch_to_cmov
	# MUST NOT fire when one path loads an immediate.
	cmpq	$0, %rdi
	je	.Lelse
	movq	$42, %rax
	jmp	.Lend
.Lelse:
	movq	$99, %rax
.Lend:
	ret
	.size	neg_cmov_test, .-neg_cmov_test
