	.text
	.globl	const_fold_test
	.type	const_fold_test, @function
const_fold_test:
	# movq $10,%rax + addq $32,%rax → movq $42,%rax
	movq	$10, %rax
	addq	$32, %rax
	ret
	.size	const_fold_test, .-const_fold_test
