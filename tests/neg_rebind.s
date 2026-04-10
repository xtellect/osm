	.text
	.globl	neg_rebind_test
	.type	neg_rebind_test, @function
neg_rebind_test:
	# NEGATIVE: %rcx is used as a shift count via %cl.
	# The rebinder MUST NOT rename the %rcx chain to another register
	# because shift instructions hardcode %cl as the count register.
	# If rebound to %r11, "shlq %r11b, %rdx" would fail at assembly time.
	movq	$3, %rcx
	shlq	%cl, %rdx
	movq	%rdx, %rax
	ret
	.size	neg_rebind_test, .-neg_rebind_test
