	.text
	.globl	movabs_shrink_test
	.type	movabs_shrink_test, @function
movabs_shrink_test:
	# movabsq with a value that fits in 32-bit sign-extended → movq
	movabsq	$42, %rax
	movabsq	$-1, %rcx
	ret
	.size	movabs_shrink_test, .-movabs_shrink_test
