	.text
	.globl	neg_strength_test
	.type	neg_strength_test, @function
neg_strength_test:
	# NEGATIVE: imul $3 but flags ARE live (jge reads OF+SF from imul).
	# strength_reduce MUST NOT fire here — lea doesn't set flags.
	imulq	$3, %rdi, %rax
	jge	.Ltarget
	movq	$0, %rax
.Ltarget:
	ret
	.size	neg_strength_test, .-neg_strength_test
