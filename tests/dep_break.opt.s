	.text
	.globl	dep_break_test
	.type	dep_break_test, @function
dep_break_test:
	# sub %eax,%eax should become xor %eax,%eax (dep-breaker canonical)
	xorl %eax, %eax
	# sub %r11,%r11 should become xor (dep-breaker)
	xorl %r11d, %r11d
	# xorpd %xmm0,%xmm0 should become xorps (shorter, same zero idiom)
	xorps %xmm0, %xmm0
	# pcmpeqb %xmm1,%xmm1 should become pcmpeqd (Intel preferred)
	pcmpeqd %xmm1, %xmm1
	ret
	.size	dep_break_test, .-dep_break_test
