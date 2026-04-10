	.text
	.globl	inc2add_test
	.type	inc2add_test, @function
inc2add_test:
	# inc should become add $1 when CF is dead (no CF consumer before ret)
	addq	$1, %rdi
	movq	%rdi, %rax
	ret
	.size	inc2add_test, .-inc2add_test
