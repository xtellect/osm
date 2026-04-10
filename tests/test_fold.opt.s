	.text
	.globl	test_fold_test
	.type	test_fold_test, @function
test_fold_test:
	# andl already sets ZF/SF; the test is redundant
	andl	$0xff, %edi
	je	.Lzero
	movl	%edi, %eax
	ret
.Lzero:
	xorl	%eax, %eax
	nop
	nop
	nop
	nop
	nop
	ret
	.size	test_fold_test, .-test_fold_test
