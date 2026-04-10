	.text
	.globl	neg_dce_test
	.type	neg_dce_test, @function
neg_dce_test:
	# NEGATIVE: addl writes %eax (32-bit, zeros upper 32 bits).
	# The subsequent movq reads all 64 bits of %rax.
	# DCE MUST NOT delete the addl even though the 32-bit write
	# "kills" only eax — %rax is live at the movq.
	# (In fact, on x86_64, a 32-bit write DOES zero bits 63:32,
	# so the addl IS the full definition of %rax. DCE should keep it.)
	addl	$1, %edi
	movl	%edi, %eax
	# But this 8-bit write does NOT kill %rax — DCE must not
	# treat movb as killing the full register.
	movb	$0x42, %cl
	movzbl	%cl, %ecx
	addq	%rcx, %rax
	ret
	.size	neg_dce_test, .-neg_dce_test
