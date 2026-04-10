	.text
	.globl	neg_dep_break_test
	.type	neg_dep_break_test, @function
neg_dep_break_test:
	# NEGATIVE: sub %eax,%ebx (different registers) is NOT a dep-breaker.
	# dep_break MUST NOT convert this to xor — it would produce a
	# different result (0 vs eax-ebx).
	movl	$10, %eax
	movl	$3, %ebx
	subl	%eax, %ebx
	movl	%ebx, %eax
	ret
	.size	neg_dep_break_test, .-neg_dep_break_test
