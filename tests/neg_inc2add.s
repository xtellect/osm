	.text
	.globl	neg_inc2add_test
	.type	neg_inc2add_test, @function
neg_inc2add_test:
	# NEGATIVE: inc followed by jc (which reads CF).
	# inc does NOT modify CF, so CF carries through from before.
	# But inc2add would convert to add which DOES modify CF,
	# potentially changing the jc outcome. MUST NOT fire.
	incq	%rdi
	jc	.Lcarry
	movq	%rdi, %rax
	ret
.Lcarry:
	xorl	%eax, %eax
	ret
	.size	neg_inc2add_test, .-neg_inc2add_test
