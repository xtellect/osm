	.text
	.globl	align_cmp_jcc_test
	.type	align_cmp_jcc_test, @function
align_cmp_jcc_test:
	# This function has a cmp/jcc pair that the alignment pass
	# should keep within a single 32-byte cache line.
	# Also tests add/jcc and test/jcc fusion pairs.
	movq	%rdi, %rax
	cmpq	$10, %rax
	jge	.Lbig
	addq	$1, %rax
	je	.Lzero
	nop
	nop
	ret
.Lbig:
	.p2align 4
	subq	$10, %rax
	nop
	nop
	nop
	jne	.Ldone
.Lzero:
	xorl	%eax, %eax
.Ldone:
	ret
	.size	align_cmp_jcc_test, .-align_cmp_jcc_test
