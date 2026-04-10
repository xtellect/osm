	.text
	.globl	neg_rat_stall_test
	.type	neg_rat_stall_test, @function
neg_rat_stall_test:
	# NEGATIVE: cmpb writes flags but does NOT write %dl.
	# rat_stall MUST NOT insert xorl %edx,%edx before cmpb because
	# cmp is read-only on its register operands — zeroing %edx
	# would destroy the value being compared.
	movq	$32, %rdx
	cmpb	$32, %dl
	je	.Lmatch
	movq	$0, %rax
	ret
.Lmatch:
	movq	$1, %rax
	ret
	.size	neg_rat_stall_test, .-neg_rat_stall_test
