	.text
	.globl	neg_stlf_test
	.type	neg_stlf_test, @function
neg_stlf_test:
	# NEGATIVE: store 32-bit, load 64-bit from same address.
	# STLF bypass can only replace load with register copy when
	# the store width >= load width. Here store is NARROWER than
	# load, so bypass MUST NOT fire (upper 32 bits come from memory,
	# not from the stored register).
	movl	%edi, 8(%rsp)
	movq	8(%rsp), %rax
	ret
	.size	neg_stlf_test, .-neg_stlf_test
