	.text
	.globl	jump_thread_test
	.type	jump_thread_test, @function
jump_thread_test:
	cmpq	$0, %rdi
	je	.Ltramp
	movq	$1, %rax
	ret
.Ltramp:
	# Trampoline: je .Ltramp should become je .Lfinal
	jmp	.Lfinal
.Lfinal:
	xorl	%eax, %eax
	ret
	.size	jump_thread_test, .-jump_thread_test
