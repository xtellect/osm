	.text
	.globl	dep_break_test
	.type	dep_break_test, @function
dep_break_test:
	# sub %eax,%eax should become xor %eax,%eax (dep-breaker canonical)
	subl	%eax, %eax
	# sub %r11,%r11 should become xor (dep-breaker)
	subq	%r11, %r11
	# xorpd %xmm0,%xmm0 should become xorps (shorter, same zero idiom)
	xorpd	%xmm0, %xmm0
	# pcmpeqb %xmm1,%xmm1 should become pcmpeqd (Intel preferred)
	pcmpeqb	%xmm1, %xmm1
	ret
	.size	dep_break_test, .-dep_break_test
