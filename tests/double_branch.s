	.text
	.globl	double_branch_test
	.type	double_branch_test, @function
double_branch_test:
	# je .L1; jmp .L2; .L1:  →  jne .L2; .L1:
	cmpq	$0, %rdi
	je	.L1
	jmp	.L2
.L1:
	movq	$1, %rax
	ret
.L2:
	xorl	%eax, %eax
	ret
	.size	double_branch_test, .-double_branch_test
