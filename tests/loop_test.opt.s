	.text
	.globl	loop_sum
	.type	loop_sum, @function
loop_sum:
	movq	$0, %rax
	movq	$10, %rcx
.L_loop:
	addq	%rcx, %rax
	subq	$1, %rcx
	jne	.L_loop
	ret
	.size	loop_sum, .-loop_sum
