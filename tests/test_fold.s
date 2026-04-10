	.text
	.globl	test_fold_test
	.type	test_fold_test, @function
test_fold_test:
	# andl already sets ZF/SF; the test is redundant
	andl	$0xff, %edi
	testl	%edi, %edi
	je	.Lzero
	movl	%edi, %eax
	ret
.Lzero:
	xorl	%eax, %eax
	ret
	.size	test_fold_test, .-test_fold_test
