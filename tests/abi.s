	.text
	.globl	leaf_with_frame
	.type	leaf_with_frame, @function
leaf_with_frame:
	# Dead frame setup — never references %rbp inside the body.
	pushq	%rbp
	movq	%rsp, %rbp
	addq	%rsi, %rdi
	movq	%rdi, %rax
	popq	%rbp
	ret
	.size	leaf_with_frame, .-leaf_with_frame

	.globl	frame_used
	.type	frame_used, @function
frame_used:
	# Frame IS used (load through %rbp). Must NOT delete.
	pushq	%rbp
	movq	%rsp, %rbp
	movq	-8(%rbp), %rax
	popq	%rbp
	ret
	.size	frame_used, .-frame_used

	.globl	tail_caller
	.type	tail_caller, @function
tail_caller:
	# call X; ret  with no stack manipulation -> jmp X
	movq	%rdi, %rax
	call	leaf_with_frame
	ret
	.size	tail_caller, .-tail_caller

	.globl	tail_unsafe
	.type	tail_unsafe, @function
tail_unsafe:
	# Stack manipulation in body -> tail call must NOT fire
	subq	$16, %rsp
	movq	%rdi, (%rsp)
	call	leaf_with_frame
	addq	$16, %rsp
	ret
	.size	tail_unsafe, .-tail_unsafe
