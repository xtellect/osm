	.text
	.globl	movzx_fold_test
	.type	movzx_fold_test, @function
movzx_fold_test:
	# Pattern 1: 32-bit write + redundant self-move
	addl	$1, %eax
	# Pattern 2: movzbl from mem + redundant movzbl from reg
	movzbl	(%rdi), %eax
	# Pattern 3: movzbl + redundant and $0xff
	movzbl	(%rdi), %ecx
	ret
	.size	movzx_fold_test, .-movzx_fold_test
