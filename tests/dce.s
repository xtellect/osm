	.text
	.globl	dce_test
	.type	dce_test, @function
dce_test:
	# movl $5, %ecx is dead: %ecx is overwritten by movl $42 before
	# any read. DCE should delete the first movl.
	movl	$5, %ecx
	movl	$42, %ecx
	movl	%ecx, %eax
	ret
	.size	dce_test, .-dce_test
