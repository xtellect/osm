	.text
	.globl	jump_thread_test
	.type	jump_thread_test, @function
jump_thread_test:
	testq	%rdi, %rdi
	je	.Lfinal
	movq	$1, %rax
	ret
.Ltramp:
	# Trampoline: je .Ltramp should become je .Lfinal
	nop
	nop
	nop
	nop
	nop
	nop
	nop
	jmp	.Lfinal
.Lfinal:
	xorl	%eax, %eax
	nop
	ret
	.size	jump_thread_test, .-jump_thread_test
