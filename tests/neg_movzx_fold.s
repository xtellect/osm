	.text
	.globl	neg_movzx_fold_test
	.type	neg_movzx_fold_test, @function
neg_movzx_fold_test:
	# NEGATIVE: movzbl followed by and $0xff, but flags from the `and`
	# ARE live (je reads ZF). movzx_fold MUST NOT delete the `and`
	# because the caller relies on the flags it sets.
	movzbl	(%rdi), %eax
	andl	$255, %eax
	je	.Lzero
	ret
.Lzero:
	xorl	%eax, %eax
	ret
	.size	neg_movzx_fold_test, .-neg_movzx_fold_test
